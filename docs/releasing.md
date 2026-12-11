# Release and compatibility

The release tag `vMAJOR.MINOR.PATCH` sets the version of the SDK archives, the installed CMake package and the public `<tactik/version.h>` header. Each component is a decimal number with no leading zeros. CMake's `SameMinorVersion` check accepts an installed version in the requested major and minor series when its version is at least the requested one. Treat every SDK upgrade as a rebuild of the application and its C++ wrapper, and rerun the application's integration tests.

Use a patch release for corrections that preserve the public API and ABI. Use a minor release for additive APIs. During the `0.x` series, also advance the minor version for incompatible changes to an installed header, exported target, function signature or public structure layout. Starting with `1.0`, reserve incompatible changes for a major release. Record a rebuild or source migration in the release notes whenever an existing consumer needs one.

The public interface lives in the installed `include/tactik` headers. The C++ facade is header-only and calls the C ABI. On Windows, match architecture, build configuration and CRT with the library. Source-tree internals, including backend headers used by some demos, can change independently of the public interface. [SDK targets](sdk.md) · [Architecture](../ARCHITECTURE.md)

For a release candidate, record the exact revision and package version in the changelog. Describe public API, ABI, CMake target and behavior changes and link to migration steps when an upgrade needs edits. Build and install the candidate into a new prefix, check the installed documentation, relocate the package and configure independent C and C++ consumers. The repository workflows exercise the installed package on Windows and Linux. [Changelog](../CHANGELOG.md) · [Windows CI](../.github/workflows/windows.yml) · [Linux CI](../.github/workflows/linux.yml)

From the checkout, run `python tools/check-doc-links.py .` for the source guides and `python tools/check-doc-links.py <prefix>/share/doc/TactikUI` for the installed guides. Substitute the actual prefix and documentation directory.

For patch tags, the Windows x86 and x64 jobs and the Linux x86-64 packaging job compare
their SDK archives with the preceding release in the same major and minor series.
Publication requires the same public C declarations and defined symbols, C record sizes,
alignments and field offsets, and imported Tactik UI CMake target names and types.
To compare two local prefixes or archives on Windows, run for example
`python tools/check-sdk-abi.py new-sdk --baseline previous-sdk --platform windows-x86`.
On Linux, use `--platform linux-x86_64` with Clang and GNU nm installed.

## Publish a tagged SDK

Commit the release changes and changelog, then tag that commit. For example, to release
`0.2.1`, run these commands from the release checkout. CMake generates the version header
when configuring the build.

```sh
git tag -a v0.2.1 -m "Tactik UI 0.2.1"
git push origin v0.2.1
```

The tag starts the Linux and Windows validation workflows. Once both pass, GitHub Actions
publishes the Debian 13 x86-64 SDK as a `.tar.gz` and the Windows x86 and x64 SDKs as
`.zip` files, along with `SHA256SUMS.txt` and generated release notes. The publish job uses
the repository's `GITHUB_TOKEN` with `contents: write` to create the GitHub Release.
Leave creation of the release entry to this job. Each archive extracts to a single
directory that can be used as `CMAKE_PREFIX_PATH`. [Release workflow](../.github/workflows/release.yml) · [SDK usage and dependencies](sdk.md)

In a Git checkout, CMake uses the nearest reachable release tag. A source archive made with
`git archive` records the release tags on the archived commit. If no tag information is
available, CMake uses `0.0.0`. To select a specific tag for a source distribution, pass it
at configure time, for example `-DTACTIK_RELEASE_TAG=v0.2.1`.

## Prepare and upload from a checkout

Build and test the same tagged revision on each platform using the project's Release build
instructions. Then run the packaging script on each host. It installs the SDK into a fresh
temporary prefix and writes the archive under `build/release`. The tag must match the version
in the build's CMake cache. [Build instructions](../README.md#build-and-run)

```sh
# Linux x86-64
python3 tools/prepare-release.py build/sdl --tag v0.2.1
```

```powershell
# Windows
python tools/prepare-release.py build/x86 --tag v0.2.1
python tools/prepare-release.py build/x64 --tag v0.2.1
```

For manual publication, collect all three archives in one `build/release` directory. Run
the preview to check the file names and SHA-256 digests. To publish an existing remote tag,
run the second command with GitHub CLI authenticated to an account with release access.
Use `--directory PATH` for a different collection directory and `--repo OWNER/REPO` to select
the destination explicitly. Use one publication method per tag. [GitHub CLI release creation](https://cli.github.com/manual/gh_release_create)

```sh
python tools/publish-release.py v0.2.1 --dry-run
python tools/publish-release.py v0.2.1
```

![Terminal preview of the three SDK archive checksums](media/release-sdk.png)

If GitHub CLI reports an interrupted upload, check the tag on the repository's Releases page.
GitHub CLI stages assets in a draft before publishing. If a draft remains, complete its
attachments using the same archives and the preview's checksum manifest, then publish the draft.

## Record validation results

Record each validated OS, architecture, toolchain, build configuration and window system alongside the results. Include test logs for runtime checks such as Windows 7 SP1, screen-reader integration and real IME composition when support is claimed for those configurations. Keep the Windows PE audit result distinct from testing on the target operating system. [Platform coverage](platforms.md) · [Test procedures](testing.md)
