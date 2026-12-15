# Engineering discipline

How C++ is written and tested in this repository. The conventions of the
individual components take precedence where they say more; nothing here
overrides an approved requirement or an actual technical fact.

## The C++ standards

C++20, applied per the C++ Core Guidelines as the
`cpp-coding-standards` skill summarizes them. The rules that matter most
here, in the code's own terms:

- **RAII everywhere.** Every resource -- memory, GLib and GObject
  references, file descriptors, cancellables, threads -- is owned by an
  object whose lifetime is the resource's lifetime. `g_autoptr` and
  `g_clear_object` on the worker threads, `std::unique_ptr` and
  `std::shared_ptr` where shared ownership is the honest answer.
- **Immutability by default.** `const` unless the object's job is to
  change. Plain-data records are copied freely between threads.
- **Explicit ownership across asynchronous boundaries.** A callback that
  outlives its owner captures shared ownership of what it needs (a
  record, a guard) -- never a raw pointer to something that may be gone
  when the answer arrives.
- **Stable identities, not positions.** Anything the UI follows across
  concurrent changes -- an operation, a task, a record -- carries its own
  id, so no bookkeeping underneath can move it.
- **No cycles a finish does not break.** An object whose callback holds a
  shared reference to itself is held by an owner that outlives the
  callback's dispatch; when that is impossible, the callback holds a weak
  reference and locks it.

## Testing

The Components workflow uses CTest and GoogleTest on Debian 13. Run a
regression test for each corrected defect. Use a private session bus for
service tests and the native headless platform for application input,
layout and frame tests. Include the actual service when testing activation,
authorization or cancellation. A fake backend establishes client behavior
only.

The sanitizer option in `Developer/Tools/build.sh` instruments first-party
code. Skia and PDFium retain their own build flags. The component gate
excludes timing and external integration suites. A skipped test supplies no
evidence for its contract. The signed package workflow checks fresh
installation, upgrade and the installed SDK before deployment.

## Review order

1. An approved requirement or an agreed correction of a real defect.
2. What the code actually does today, read from the code.
3. The API contracts of the toolkit, the framework and the pinned
   third-party libraries, read from their headers and their sources --
   never assumed from a newer upstream release.
4. These guidelines.
