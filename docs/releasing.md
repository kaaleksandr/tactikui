# Release and compatibility

The version in the root CMake project is the SDK package version. CMake's `SameMinorVersion` check accepts an installed version in the requested major and minor series when its version is at least the requested one. This check compares versions. The project currently makes no separate cross-release ABI stability guarantee. Treat an SDK upgrade as a rebuild of the application and its C++ wrapper, and rerun the application's integration tests.

The public interface lives in the installed `include/tactik` headers. The C++ facade is header-only and calls the C ABI. On Windows, match architecture, build configuration and CRT with the library. Source-tree internals, including backend headers used by some demos, can change independently of the public interface. [SDK targets](sdk.md) · [Architecture](../ARCHITECTURE.md)

For a release candidate, record the exact revision and package version in the changelog. Describe public API, ABI, CMake target and behavior changes and link to migration steps when an upgrade needs edits. Build and install the candidate into a new prefix, check the installed documentation, relocate the package and configure independent C and C++ consumers. The repository workflows exercise the installed package on Windows and Linux. [Changelog](../CHANGELOG.md) · [Windows CI](../.github/workflows/windows.yml) · [Linux CI](../.github/workflows/linux.yml)

From the checkout, run `python tools/check-doc-links.py .` for the source guides and `python tools/check-doc-links.py <prefix>/share/doc/TactikUI` for the installed guides. Substitute the actual prefix and documentation directory.

Record each validated OS, architecture, toolchain, build configuration and window system alongside the results. Include test logs for runtime checks such as Windows 7 SP1, screen-reader integration and real IME composition when support is claimed for those configurations. Keep the Windows PE audit result distinct from testing on the target operating system. [Platform coverage](platforms.md) · [Test procedures](testing.md)
