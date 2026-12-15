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
  when the answer arrives. Every asynchronous answer in the store checks
  the guard of the owner that asked for it.
- **Stable identities, not positions.** Anything the UI follows across
  concurrent changes -- an operation, a task, a record -- carries its own
  id, so no bookkeeping underneath can move it.
- **No cycles a finish does not break.** An object whose callback holds a
  shared reference to itself is held by an owner that outlives the
  callback's dispatch; when that is impossible, the callback holds a weak
  reference and locks it.

The skill is pinned and installed locally for the agent sessions that
work here (see the session record in `progress.md`); the guidelines it
summarizes are upstream at isocpp.github.io.

## The testing discipline

GoogleTest through CTest, per the `cpp-testing` skill, with this
repository's own conventions:

- **Every confirmed defect gets a regression test** that fails against
  the uncorrected code: the 0.1.1 description-markup null crash, the
  vector-position operation identities, the toolbar's fixed-width
  overflow.
- **Tests run the real startup path wherever they can**: the window tests
  build the whole store on the headless session the toolkit's test
  driver provides; the operations tests take real answers from the real
  Flatpak worker; the integration tests (labelled `integration`) talk to
  the real PackageKit and the real Flathub in the disposable systems of
  the integration workflow, and skip themselves honestly where a service
  is not there.
- **The suites run under AddressSanitizer and UndefinedBehaviorSanitizer**
  in the integration workflow's sanitizer job (`Developer/Tools/build.sh
  --sanitize address,undefined`, first-party code only). A finding is
  investigated and resolved, or documented with technically justified
  evidence -- never suppressed.
- **Timing-labelled suites stay out of the gate** (`--label-exclude
  timing`), as ever; the integration-labelled ones run where their
  services are.
- **The graphical tests render real frames** (`TestInput::presentFrame`)
  and keep them as the run's evidence (`build/<component>/layout-evidence`
  in CI), because a layout that only computes is not a layout that shows.

## Review order

1. An approved requirement or an agreed correction of a real defect.
2. What the code actually does today, read from the code.
3. The API contracts of the toolkit, the framework and the pinned
   third-party libraries, read from their headers and their sources --
   never assumed from a newer upstream release.
4. These guidelines.
