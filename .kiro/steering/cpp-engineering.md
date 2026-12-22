---
inclusion: always
---

# C++ engineering and source organization

## Organization

- Name directories, files, classes and targets after their actual responsibility. Do not use bare Common, Utils, Helpers, Misc, Backend, Frontend, Core, Shared, Manager, Controller or SystemUIServer containers. Words such as Service, Manager or Model are fine when they are qualified by a precise responsibility.
- Top-level components use PascalCase. Component-internal directories keep the existing lowercase convention (`src`, `tests`, `data`, `po`).
- Do not create empty directories, speculative modules, one directory per trivial class, forwarding wrappers, factories without a purpose, or splits made only for line count.
- Relocate with `git mv` so history follows. In the same change, update CMake sources, include directories, generated headers, translations, resource installation, the `Distribution/Debian/versions` mapping, fingerprints, workflows, fixtures and SDK examples.
- TilanuxUI public headers keep their installed `ui/*.h` paths through the explicit header map. Do not keep compatibility copies.
- Preserve copyright notices, SPDX identifiers, upstream authors and modification notices on moved or split files. Credit new first-party code to Asaad Khan using the existing header style. Do not claim third-party code. Verify the license before adding any dependency.

## C++ rules

- Use the component's existing standard (C++20 where established), toolchain, formatting, namespaces and API conventions.
- Manage resources with RAII, including file descriptors, D-Bus matches, name watches, pending calls, timers, subscriptions, inhibitors, mounts, locks and GPU resources. Prefer values and unique ownership. Raw pointers and references are bounded observers only.
- Before destroying a target, disconnect its callbacks, cancel its pending calls and invalidate its generations. Lambdas must not capture presentation objects that outlive them. Use `base::WeakPtr` for posted work.
- Keep UI and scene mutations on the owning event loop. Release GPU resources on their context. Do not add detached threads, `volatile` synchronization, sleeps or timers to hide races. A deadline may only detect failure.
- Validate sizes, indices, signed and unsigned conversions, narrowing, overflow-prone arithmetic, optionals, D-Bus replies and external data. Do not use undefined behavior, dangling views or invalid iterators.
- Handle failures at their source. Check subprocess exit status. Clean up partial acquisitions. Return actionable errors. Never log credentials or private account data. Do not add fallbacks that hide defects.
- Keep APIs cohesive. Use strong types where they prevent errors. Avoid boolean-heavy APIs, needless inheritance or polymorphism, event buses and speculative extension points.
- Performance: no extra copies, GPU allocations, polling, repeated service creation, duplicate tracking or duplicate wallpaper decoding. Release inactive presentation resources.
- Keep comments short and in English. Explain invariants, ownership, security boundaries and non-obvious constraints. No conversational commentary.
- The visual appearance is frozen. Do not change control geometry, themes, decorations, colors, typography, icons, materials, spacing, layouts or animation design.
