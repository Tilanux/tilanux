#!/usr/bin/env python3
# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""Run the correctness analyzers over one component build and compare findings.

  static-analysis.py run --root R --build B --source DIR[,DIR...] --out O
                         [--tools clang-tidy,cppcheck,gcc-warnings,gcc-analyzer]
                         [--jobs N]
  static-analysis.py delta --baseline F --current F [--renames F] --out O

`run` analyzes the first-party translation units of the compilation database
B/compile_commands.json whose files lie in the component's source
directories (third_party trees excluded), with Clang-Tidy (Clang Static
Analyzer and correctness checks, plus Clang's own warnings), Cppcheck,
GCC's correctness warnings and GCC's -fanalyzer. It writes findings.tsv
(tool, check, severity, path, line, message; repository-relative paths),
units.tsv (the status of every unit each tool analyzed) and the raw logs.
A unit an analyzer could not finish is reported as failed or timed out and
makes the run exit 3, after every result is written.

`delta` compares two findings files by tool, check, path and message, so
that moved lines do not count as new findings; --renames takes the output
of `git diff --find-renames --name-status BASE HEAD` to follow moved files.
"""
import argparse
import collections
import concurrent.futures
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import time
from pathlib import Path

# Correctness checks only. Style, naming, readability and modernization
# rules stay off; the performance subset is the copies and moves the
# engineering rules forbid.
CLANG_TIDY_CHECKS = ",".join([
    "-*",
    "clang-diagnostic-*",
    "clang-analyzer-*",
    "-clang-analyzer-osx.*",
    "-clang-analyzer-optin.osx.*",
    "-clang-analyzer-optin.mpi.*",
    "-clang-analyzer-webkit.*",
    "-clang-analyzer-optin.performance.Padding",
    "bugprone-*",
    "-bugprone-easily-swappable-parameters",
    "cert-err33-c",
    "cert-err34-c",
    "cert-dcl58-cpp",
    "cert-env33-c",
    "cert-flp30-c",
    "cert-mem57-cpp",
    "cert-oop57-cpp",
    "cert-oop58-cpp",
    "cppcoreguidelines-slicing",
    "cppcoreguidelines-virtual-class-destructor",
    "misc-redundant-expression",
    "misc-throw-by-value-catch-by-reference",
    "misc-unconventional-assign-operator",
    "misc-uniqueptr-reset-release",
    "performance-move-const-arg",
    "performance-noexcept-move-constructor",
    "performance-for-range-copy",
    "performance-unnecessary-copy-initialization",
])
# The compiler warnings both compilers add to the build's own flags.
COMPILER_WARNINGS = ["-Wall", "-Wextra", "-Wno-unused-parameter", "-Wno-missing-field-initializers"]
GCC_WARNINGS = COMPILER_WARNINGS + [
    "-Wnull-dereference", "-Wduplicated-cond", "-Wduplicated-branches", "-Wlogical-op",
    "-Wformat=2",
]
# Each analyzer process may use this much address space; a unit that needs
# more fails on its own instead of exhausting the machine, and the number
# of parallel analyses follows from the memory available.
UNIT_MEMORY = 4 << 30
RESERVED_MEMORY = 2 << 30
CLANG_TIDY_TIMEOUT = 1200
GCC_TIMEOUT = 1800
CPPCHECK_TIMEOUT = 4 * 3600
DIAGNOSTIC = re.compile(r"^(?P<path>[^:\s][^:]*):(?P<line>\d+):(?:\d+:)? (?P<severity>warning|error): "
                        r"(?P<message>.*?) \[(?P<check>[^\]]+)\]$")
FINDINGS_HEADER = "tool\tcheck\tseverity\tpath\tline\tmessage\n"


class Component:
    """The repository root and the source directories of one component."""

    def __init__(self, root, sources):
        self.root = Path(root).resolve()
        self.sources = [(self.root / source).resolve() for source in sources]

    def owns(self, path):
        """Whether an absolute path is a first-party source of the component."""
        resolved = Path(path).resolve()
        if "third_party" in resolved.parts:
            return False
        return any(resolved.is_relative_to(source) for source in self.sources)

    def relative(self, path, directory):
        """The repository-relative form of a diagnostic path, or None."""
        candidate = Path(path)
        if not candidate.is_absolute():
            candidate = Path(directory) / candidate
        if not self.owns(candidate):
            return None
        return candidate.resolve().relative_to(self.root).as_posix()


def arguments_of(entry):
    arguments = entry.get("arguments") or shlex.split(entry["command"])
    # A compiler launcher (ccache) is not part of the compilation.
    while arguments and Path(arguments[0]).name in ("ccache", "sccache"):
        arguments = arguments[1:]
    return arguments


def load_units(build, component):
    database = Path(build) / "compile_commands.json"
    entries = json.loads(database.read_text())
    units = []
    seen = set()
    for entry in entries:
        file = Path(entry["file"])
        if not file.is_absolute():
            file = Path(entry["directory"]) / file
        if not component.owns(file):
            continue
        key = file.resolve()
        if key in seen:
            continue
        seen.add(key)
        units.append(dict(entry, file=str(key), arguments=arguments_of(entry)))
    return units


def clean(message):
    return " ".join(message.split())


def parse(output, directory, component, tool_of):
    findings = set()
    for line in output.splitlines():
        match = DIAGNOSTIC.match(line.strip())
        if not match:
            continue
        path = component.relative(match["path"], directory)
        if path is None:
            continue
        check = match["check"].split(",")[0]
        findings.add((tool_of(check), check, match["severity"], path, int(match["line"]),
                      clean(match["message"])))
    return findings


OUT_OF_MEMORY = re.compile(r"out of memory|std::bad_alloc|Cannot allocate memory")
# Retrying out-of-memory units one at a time stops starting new attempts
# after this long, per analyzer; the rest stay reported as failed.
RETRY_BUDGET = 3600


def available_memory():
    try:
        with open("/proc/meminfo") as file:
            for line in file:
                if line.startswith("MemAvailable:"):
                    return int(line.split()[1]) * 1024
    except OSError:
        pass
    return None


def run_parallel(units, jobs, analyze):
    """Analyzes the units in parallel, each within its memory share.

    A unit that ran out of its share is analyzed again on its own with the
    memory the machine has available, within the retry budget.
    """
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        results = list(pool.map(lambda unit: analyze(unit, UNIT_MEMORY), units))
    available = available_memory()
    if available is None or available - RESERVED_MEMORY <= UNIT_MEMORY:
        return results
    started = time.monotonic()
    for index, (unit, status, output, _) in enumerate(results):
        if status in (0, None, "skipped") or not OUT_OF_MEMORY.search(output):
            continue
        if time.monotonic() - started > RETRY_BUDGET:
            break
        results[index] = analyze(unit, available - RESERVED_MEMORY)
    return results


def parallel_jobs(requested):
    """The parallel analyses the CPUs and the available memory allow."""
    available = available_memory()
    if available is None:
        return requested
    return max(1, min(requested, (available - RESERVED_MEMORY) // UNIT_MEMORY))


def execute(command, directory, timeout, memory):
    started = time.monotonic()
    if shutil.which("prlimit"):
        command = ["prlimit", f"--as={memory}", "--"] + command
    try:
        completed = subprocess.run(command, cwd=directory, stdout=subprocess.PIPE,
                                   stderr=subprocess.STDOUT, text=True, errors="replace",
                                   timeout=timeout, check=False)
        return completed.returncode, completed.stdout, time.monotonic() - started
    except subprocess.TimeoutExpired as expired:
        output = expired.stdout or ""
        if isinstance(output, bytes):
            output = output.decode(errors="replace")
        return None, output, time.monotonic() - started


def run_clang_tidy(units, build, component, jobs, log):
    sources = "|".join(re.escape(str(source)) + "/" for source in component.sources)
    base = [shutil.which("clang-tidy"), "--quiet", "-p", str(build), f"--checks={CLANG_TIDY_CHECKS}",
            f"--header-filter=^({sources})", "--exclude-header-filter=.*/third_party/.*",
            # The database is GCC's; Clang ignores the options it lacks.
            "--extra-arg=-Wno-unknown-warning-option", "--extra-arg=-Wno-unused-command-line-argument",
            "--extra-arg=-Wno-ignored-optimization-argument"]
    base += [f"--extra-arg={flag}" for flag in COMPILER_WARNINGS]

    def analyze(unit, memory):
        status, output, seconds = execute(base + [unit["file"]], unit["directory"], CLANG_TIDY_TIMEOUT, memory)
        return unit, status, output, seconds

    findings, statuses = set(), []
    for unit, status, output, seconds in run_parallel(units, jobs, analyze):
        log.write(f"### {unit['file']} (exit {status}, {seconds:.0f} s)\n{output}\n")
        findings |= parse(output, unit["directory"], component, lambda check: "clang-tidy")
        # clang-tidy exits non-zero when the unit did not compile for Clang.
        state = "timeout" if status is None else ("ok" if status == 0 else "failed")
        statuses.append(("clang-tidy", unit["file"], state, seconds))
    return findings, statuses


def gcc_arguments(arguments, tool):
    """The build's compilation writing nothing, with the tool's diagnostics.

    The warnings keep the build's optimization, which their flow analysis
    needs; the analyzer runs unoptimized, because inlining and dead-code
    elimination remove the paths it reports on.
    """
    result = []
    skip = False
    for argument in arguments:
        if skip:
            skip = False
            continue
        if argument in ("-o", "-MF", "-MT", "-MQ"):
            skip = True
            continue
        if argument in ("-MD", "-MMD") or argument.startswith("-Werror"):
            continue
        if tool == "gcc-analyzer" and re.fullmatch(r"-O.*", argument):
            continue
        result.append(argument)
    result += ["-o", os.devnull, "-fdiagnostics-plain-output"]
    if tool == "gcc-analyzer":
        return result + ["-O0", "-fanalyzer"]
    return result + GCC_WARNINGS


def run_gcc(units, component, jobs, log, tool):
    def analyze(unit, memory):
        arguments = unit["arguments"]
        compiler = Path(arguments[0]).name
        if not re.fullmatch(r"(g\+\+|gcc|c\+\+|cc)(-\d+)?", compiler):
            return unit, "skipped", f"{compiler} is not GCC\n", 0.0
        status, output, seconds = execute(gcc_arguments(arguments, tool), unit["directory"], GCC_TIMEOUT, memory)
        return unit, status, output, seconds

    def accepted(check):
        return check.startswith("-Wanalyzer") == (tool == "gcc-analyzer")

    findings, statuses = set(), []
    for unit, status, output, seconds in run_parallel(units, jobs, analyze):
        log.write(f"### {unit['file']} (exit {status}, {seconds:.0f} s)\n{output}\n")
        if status == "skipped":
            statuses.append((tool, unit["file"], "skipped", seconds))
            continue
        findings |= {row for row in parse(output, unit["directory"], component, lambda check: tool)
                     if accepted(row[1])}
        state = "timeout" if status is None else ("ok" if status == 0 else "failed")
        statuses.append((tool, unit["file"], state, seconds))
    return findings, statuses


def run_cppcheck(units, out, component, jobs, log):
    database = out / "cppcheck-compile_commands.json"
    database.write_text(json.dumps([{"directory": unit["directory"], "file": unit["file"],
                                     "command": shlex.join(unit["arguments"])} for unit in units]))
    separator = "\x1f"
    template = separator.join(["{file}", "{line}", "{severity}", "{id}", "{message}"])
    raw = out / "cppcheck-raw.txt"
    command = [shutil.which("cppcheck"), f"--project={database}", "--enable=warning,performance,portability",
               "--std=c++20", "--check-level=exhaustive", "--inline-suppr", "--quiet",
               "--suppress=missingIncludeSystem",
               f"-j{jobs}", f"--template={template}", f"--output-file={raw}",
               f"--cppcheck-build-dir={out / 'cppcheck-build'}"]
    (out / "cppcheck-build").mkdir(exist_ok=True)
    status, output, seconds = execute(command, out, CPPCHECK_TIMEOUT, UNIT_MEMORY)
    log.write(f"### cppcheck (exit {status}, {seconds:.0f} s)\n{output}\n")
    findings = set()
    if raw.exists():
        for line in raw.read_text(errors="replace").splitlines():
            fields = line.split(separator)
            # Information rows describe the analysis (its limits), not the code.
            if len(fields) != 5 or not fields[1].isdigit() or fields[2] == "information":
                continue
            path = component.relative(fields[0], out)
            if path is None:
                continue
            findings.add(("cppcheck", fields[3], fields[2], path, int(fields[1]), clean(fields[4])))
    state = "timeout" if status is None else ("ok" if status == 0 else "failed")
    return findings, [("cppcheck", unit["file"], state, seconds / max(len(units), 1)) for unit in units]


def write_findings(path, findings):
    with open(path, "w") as file:
        file.write(FINDINGS_HEADER)
        for row in sorted(findings, key=lambda row: (row[0], row[3], row[4], row[1], row[5])):
            file.write("\t".join(str(field) for field in row) + "\n")


def read_findings(path):
    rows = []
    with open(path) as file:
        for line in file:
            if line == FINDINGS_HEADER or not line.strip():
                continue
            tool, check, severity, source, number, message = line.rstrip("\n").split("\t", 5)
            rows.append((tool, check, severity, source, int(number), message))
    return rows


def command_run(options):
    component = Component(options.root, options.source.split(","))
    build = Path(options.build).resolve()
    out = Path(options.out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    units = load_units(build, component)
    options.jobs = parallel_jobs(options.jobs)
    print(f"{len(units)} units, {options.jobs} parallel analyses")
    if not units:
        print(f"No first-party units of {options.source} in {build}/compile_commands.json", file=sys.stderr)
        return 1
    tools = [tool for tool in options.tools.split(",") if tool]
    findings, statuses = set(), []
    for tool in tools:
        binary = {"clang-tidy": "clang-tidy", "cppcheck": "cppcheck", "gcc-warnings": "gcc",
                  "gcc-analyzer": "gcc"}.get(tool)
        if binary is None or shutil.which(binary) is None:
            print(f"Analyzer {tool} is not available", file=sys.stderr)
            return 1
        started = time.monotonic()
        with open(out / f"{tool}.log", "w") as log:
            if tool == "clang-tidy":
                found, states = run_clang_tidy(units, build, component, options.jobs, log)
            elif tool.startswith("gcc-"):
                found, states = run_gcc(units, component, options.jobs, log, tool)
            else:
                found, states = run_cppcheck(units, out, component, options.jobs, log)
        findings |= found
        statuses += states
        print(f"{tool}: {len(found)} findings over {len(units)} units in {time.monotonic() - started:.0f} s")
    write_findings(out / "findings.tsv", findings)
    with open(out / "units.tsv", "w") as file:
        file.write("tool\tunit\tstatus\tseconds\n")
        for tool, unit, state, seconds in statuses:
            file.write(f"{tool}\t{component.relative(unit, '/')}\t{state}\t{seconds:.1f}\n")
    counts = collections.Counter(row[0] for row in findings)
    states = collections.Counter((tool, state) for tool, _, state, _ in statuses)
    with open(out / "summary.md", "w") as file:
        file.write(f"### {options.source}\n\n{len(units)} first-party units.\n\n")
        file.write("| Tool | Findings | Units ok | Failed | Timed out | Skipped |\n|---|---|---|---|---|---|\n")
        for tool in tools:
            file.write(f"| {tool} | {counts[tool]} | {states[(tool, 'ok')]} | {states[(tool, 'failed')]} | "
                       f"{states[(tool, 'timeout')]} | {states[(tool, 'skipped')]} |\n")
    incomplete = sum(count for (tool, state), count in states.items() if state in ("failed", "timeout"))
    if incomplete:
        print(f"{incomplete} analyses did not complete; see units.tsv", file=sys.stderr)
        return 3
    return 0


def command_delta(options):
    renames = {}
    if options.renames:
        for line in Path(options.renames).read_text().splitlines():
            fields = line.split("\t")
            if len(fields) == 3 and fields[0].startswith("R"):
                renames[fields[1]] = fields[2]

    def key(row):
        tool, check, _, path, _, message = row
        return tool, check, renames.get(path, path), message

    baseline = read_findings(options.baseline)
    current = read_findings(options.current)
    remaining = collections.Counter(key(row) for row in baseline)
    introduced = []
    for row in current:
        if remaining[key(row)] > 0:
            remaining[key(row)] -= 1
        else:
            introduced.append(row)
    current_keys = collections.Counter(key(row) for row in current)
    resolved = []
    for row in baseline:
        if current_keys[key(row)] > 0:
            current_keys[key(row)] -= 1
        else:
            resolved.append(row)
    out = Path(options.out)
    out.mkdir(parents=True, exist_ok=True)
    write_findings(out / "introduced.tsv", introduced)
    write_findings(out / "resolved.tsv", resolved)
    print(f"introduced {len(introduced)}, resolved {len(resolved)}, baseline {len(baseline)}, current {len(current)}")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    run = commands.add_parser("run")
    run.add_argument("--root", required=True)
    run.add_argument("--build", required=True)
    run.add_argument("--source", required=True)
    run.add_argument("--out", required=True)
    run.add_argument("--tools", default="clang-tidy,cppcheck,gcc-warnings,gcc-analyzer")
    run.add_argument("--jobs", type=int, default=os.cpu_count() or 1)
    delta = commands.add_parser("delta")
    delta.add_argument("--baseline", required=True)
    delta.add_argument("--current", required=True)
    delta.add_argument("--renames")
    delta.add_argument("--out", required=True)
    options = parser.parse_args()
    return command_run(options) if options.command == "run" else command_delta(options)


if __name__ == "__main__":
    sys.exit(main())
