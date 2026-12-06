# CI incidents

Every abnormal event of the CI or of the circuit, logged as soon as it is noticed: where, symptom
(with figures), cause, action, status (open, watched, closed). Open and watched entries are
reviewed at the end of each work session.

## 2026-12-06 — PR #1, Verification · MSVC: compiler flags rewritten into paths

- **Symptom**: CMake's compiler check failed; the command line showed
  `C:/Program Files/Git/fsanitize=address`.
- **Cause**: Git Bash (MSYS) rewrites arguments that look like POSIX paths, here
  `-DCMAKE_CXX_FLAGS=/fsanitize=address`.
- **Action**: `MSYS2_ARG_CONV_EXCL='*'` in `ci/adapters/cpp/build.sh`; ASan with MSVC also needs
  no `/RTC1`, no incremental linking, and its runtime on `PATH`.
- **Status**: closed (run 47591720105 green).

## 2026-12-06 — PR #1, Verification · MSVC: job hanging in the tests

- **Symptom**: "Build and test" still running after 4 minutes (other jobs: under 1 min 40 s);
  logs unavailable while the job runs; run cancelled by the next push.
- **Cause (probable)**: the debug C runtime reports `abort()` (termination test of the `enforce`
  contract semantic) in a dialog box that waits for a click.
- **Action**: the test sends the report to stderr (`_set_abort_behavior`, `_CrtSetReportMode`);
  `ctest --timeout 300` and a 120 s timeout in `cmake/expect_termination.cmake`, so a hanging test
  fails instead of holding the job until its 60-minute limit.
- **Status**: closed (run 47591720105: Verification · MSVC green).

## 2026-12-06 — PR #2, Release · Clang 18 (both architectures): module scanning

- **Symptom**: every compilation failed at `CMAKE_CXX_COMPILER_CLANG_SCAN_DEPS-NOTFOUND`; Clang 23,
  GCC and Apple Clang passed. Not seen in PR #1, whose bootstrap sample had no Clang 18 job.
- **Cause**: with C++20 or later and Ninja, CMake scans sources for modules by default and needs
  `clang-scan-deps`, which Ubuntu ships in `clang-tools-18`, not in `clang-18`.
- **Action**: `CMAKE_CXX_SCAN_FOR_MODULES OFF` (no modules, charter §5.4).
- **Status**: closed (run 47592170635: 25 jobs green).
