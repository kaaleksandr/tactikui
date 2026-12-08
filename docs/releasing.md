# Release and compatibility

The version in the root CMake project is the SDK package version. CMake's `SameMinorVersion` check accepts an installed version in the requested major and minor series when its version is at least the requested one. This check compares versions. The project currently makes no separate cross-release ABI stability guarantee. Treat an SDK upgrade as a rebuild of the application and its C++ wrapper, and rerun the application's integration tests.

The public interface lives in the installed `include/tactik` headers. The C++ facade is header-only and calls the C ABI. On Windows, match architecture, build configuration and CRT with the library. Source-tree internals, including backend headers used by some demos, can change independently of the public interface. [SDK targets](sdk.md) · [Architecture](../ARCHITECTURE.md)

For a release candidate, record the exact revision and package version in the changelog. Describe public API, ABI, CMake target and behavior changes and link to migration steps when an upgrade needs edits. Build and install the candidate into a new prefix, check the installed documentation, relocate the package and configure independent C and C++ consumers. The repository workflows exercise the installed package on Windows and Linux. [Changelog](../CHANGELOG.md) · [Windows CI](../.github/workflows/windows.yml) · [Linux CI](../.github/workflows/linux.yml)

From the checkout, run `python tools/check-doc-links.py .` for the source guides and `python tools/check-doc-links.py <prefix>/share/doc/TactikUI` for the installed guides. Substitute the actual prefix and documentation directory.

## Publish a tagged SDK

Commit the release version and changelog, then tag that commit. For example, for CMake version
`0.2.0`, run these commands from the release checkout.

```sh
git tag -a v0.2.0 -m "Tactik UI 0.2.0"
git push origin v0.2.0
```

The tag starts the Linux and Windows validation workflows. Once both pass, GitHub Actions
publishes the Debian 13 x86-64 SDK as a `.tar.gz` and the Windows x86 and x64 SDKs as
`.zip` files, along with `SHA256SUMS.txt` and generated release notes. The publish job uses
the repository's `GITHUB_TOKEN` with `contents: write`. Each archive extracts to a single
directory that can be used as `CMAKE_PREFIX_PATH`. [Release workflow](../.github/workflows/release.yml) · [SDK usage and dependencies](sdk.md)

## Prepare and upload from a checkout

Build and test the same tagged revision on each platform using the project's Release build
instructions. Then run the packaging script on each host. It installs the SDK into a fresh
temporary prefix and writes the archive under `build/release`. The tag must match the version
in the build's CMake cache. [Build instructions](../README.md#build-and-run)

```sh
# Linux x86-64
python3 tools/prepare-release.py build/sdl --tag v0.2.0
```

```powershell
# Windows
python tools/prepare-release.py build/x86 --tag v0.2.0
python tools/prepare-release.py build/x64 --tag v0.2.0
```

For manual publication, collect all three archives in one `build/release` directory. Run
the preview to check the file names and SHA-256 digests. To publish an existing remote tag,
run the second command with GitHub CLI authenticated to an account with release access.
Use `--directory PATH` for a different collection directory and `--repo OWNER/REPO` to select
the destination explicitly. Use one publication method per tag. [GitHub CLI release creation](https://cli.github.com/manual/gh_release_create)

```sh
python tools/publish-release.py v0.2.0 --dry-run
python tools/publish-release.py v0.2.0
```

![Terminal preview of the three SDK archive checksums](media/release-sdk.png)

If GitHub CLI reports an interrupted upload, check the tag on the repository's Releases page.
GitHub CLI stages assets in a draft before publishing. If a draft remains, complete its
attachments using the same archives and the preview's checksum manifest, then publish the draft.

## Record validation results

Record each validated OS, architecture, toolchain, build configuration and window system alongside the results. Include test logs for runtime checks such as Windows 7 SP1, screen-reader integration and real IME composition when support is claimed for those configurations. Keep the Windows PE audit result distinct from testing on the target operating system. [Platform coverage](platforms.md) · [Test procedures](testing.md)
