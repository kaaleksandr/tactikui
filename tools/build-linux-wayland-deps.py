#!/usr/bin/env python3
"""@file build-linux-wayland-deps.py
@brief Build patched libdecor into a private prefix.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import tarfile
import urllib.request


def prepare_source(name, specification, directory):
    """@brief Checks the fixed archive and extracts the source code into its own catalog.
    @param name A non-empty dependency name for a separate source catalog.
    @param specification Manifest with archive, url and SHA-256; network file is not executed.
    @param directory Own build directory; system directories do not change.
    @return Source Path; exception for incorrect hash or insecure archive.
    """
    archive = directory / specification["archive"]
    if not archive.exists():
        with urllib.request.urlopen(specification["url"], timeout=60) as response:
            archive.write_bytes(response.read())
    if hashlib.sha256(archive.read_bytes()).hexdigest() != specification["sha256"]:
        raise RuntimeError("SHA-256 mismatch: " + str(archive))
    source = directory / (name + "-source")
    if not source.exists():
        # Archives have one root directory; filter prohibits access to their own source.
        source.mkdir()
        with tarfile.open(archive) as package:
            for member in package.getmembers():
                parts = Path(member.name).parts
                if len(parts) < 2:
                    continue
                member.name = str(Path(*parts[1:]))
                package.extract(member, source, filter="data")
    return source


def replace_source(path, previous, replacement):
    """@brief Apply a unique source replacement and recognize previously patched sources.
    @param path File to patch inside the private dependency source tree.
    @param previous Expected source fragment that occurs exactly once.
    @param replacement Complete replacement text. Repeated application preserves the file.
    @return None. Raises RuntimeError if the expected fragment is missing or ambiguous.
    """
    contents = path.read_text(encoding="utf-8")
    # A cached source tree can already contain this patch with older comment wording.
    block_comment = r"/\*.*?\*/"
    if re.sub(block_comment, "", replacement, flags=re.S) in re.sub(
        block_comment, "", contents, flags=re.S
    ):
        return
    if contents.count(previous) != 1:
        raise RuntimeError("Unexpected patch location: " + str(path))
    path.write_text(contents.replace(previous, replacement), encoding="utf-8")


def patch_libdecor(source):
    """@brief Patch GTK initialization and clear seat references before destroying decorations.
    @param source Private source directory for pinned libdecor 0.2.2.
    @return None. Preserves the display and prevents late events from using a destroyed frame.
    """
    replace_source(
        source / "src/plugins/gtk/libdecor-gtk.c",
        """static void
libdecor_plugin_gtk_frame_free(struct libdecor_plugin *plugin,
\t\t\t\t struct libdecor_frame *frame)
{
\tstruct libdecor_frame_gtk *frame_gtk =
\t\t(struct libdecor_frame_gtk *) frame;""",
        """/**
 * @brief Clear seat references to surfaces owned by the frame being destroyed.
 * @param plugin_gtk Non-null GTK plugin with an initialized seat list, borrowed.
 * @param frame_gtk Non-null frame, borrowed before its surfaces are destroyed.
 * @return No return value. Releases this frame’s pointer grab and preserves other windows’ focus.
 */
static void
tactik_release_frame_focus(
    struct libdecor_plugin_gtk *plugin_gtk,
    struct libdecor_frame_gtk *frame_gtk)
{
    struct seat *seat;
    wl_list_for_each(seat, &plugin_gtk->seat_list, link)
    {
        /* wl_surface.Leave may not arrive before roundtrip on destruction SDL window. */
        if (seat->pointer_focus &&
            (seat->pointer_focus == frame_gtk->headerbar.wl_surface ||
             seat->pointer_focus == frame_gtk->shadow.wl_surface))
        {
            seat->pointer_focus = NULL;
            seat->grabbed = false;
        }
        if (seat->touch_focus &&
            (seat->touch_focus == frame_gtk->headerbar.wl_surface ||
             seat->touch_focus == frame_gtk->shadow.wl_surface))
        {
            seat->touch_focus = NULL;
        }
    }
}

/**
 * @brief Remove the seat links, destroys GTK-frame widgets, surfaces and buffers.
 * @param plugin Borrowed alive GTK-plugin, not NULL; seat-list.
 * @param frame Released frame, not NULL; The structure itself is then released by libdecor.
 * @return Nothing; late cursor_surface.Enter no longer sees the remote scenery.
 */
static void
libdecor_plugin_gtk_frame_free(
    struct libdecor_plugin *plugin,
    struct libdecor_frame *frame)
{
    struct libdecor_frame_gtk *frame_gtk = (struct libdecor_frame_gtk *)frame;
    tactik_release_frame_focus((struct libdecor_plugin_gtk *)plugin, frame_gtk);""",
    )
    replace_source(
        source / "src/plugins/gtk/libdecor-gtk.c",
        "static void\nfree_border_component(struct border_component *border_component)",
        """/**
 * @brief Remove the frame binding and release the surfaces, buffer and outputs list component.
 * @param border_component The borrowed component of the removed frame, not NULL.
 * @return Nothing; seat links must be removed prior to call.
 */
static void
free_border_component(struct border_component *border_component)""",
    )
    replace_source(
        source / "src/plugins/gtk/libdecor-gtk.c",
        "\t\twl_surface_destroy(border_component->wl_surface);",
        """        /* Late input does not have to get the remote frame through user_data/tag. */
        wl_surface_set_user_data(border_component->wl_surface, NULL);
        wl_proxy_set_tag((struct wl_proxy *)border_component->wl_surface, NULL);
        wl_surface_destroy(border_component->wl_surface);""",
    )
    replace_source(
        source / "src/plugins/gtk/libdecor-gtk.c",
        "static struct libdecor_plugin *\nlibdecor_plugin_new(struct libdecor *context)",
        """/**
 * @brief Creates GTK-plugin, saving the settings of the already open display when re-init.
 * @param context Borrowed live context of libdecor; not NULL, plugin.
 * @return Owner of the plugin or NULL when the configuration fails; released through destroy.
 */
static struct libdecor_plugin *
libdecor_plugin_new(struct libdecor *context)""",
    )
    replace_source(
        source / "src/plugins/gtk/libdecor-gtk.c",
        '\tgdk_set_allowed_backends("wayland");\n\tgtk_disable_setlocale();',
        '''    /* GTK3 retains the previous allowed_backends string on repeated calls.
     * The open display means that GTK Configured with an application or past context. */
    if (!gdk_display_get_default())
    {
        gdk_set_allowed_backends("wayland");
        gtk_disable_setlocale();
    }''',
    )


def patch_fontconfig(source):
    """@brief Expose live heap references to LSan while preserving the on-disk cache ABI.
    @param source Private Fontconfig 2.15.0 source directory used for diagnostics.
    @return Nothing; FcRefIsConst retains previous mmap biases and rewritten caches.
    """
    replace_source(
        source / "src/fcdir.c",
        "FcBool\nFcDirScanConfig",
        """/**
 * @brief Scans the catalog without transmitting NULL qsort with an empty list of files.
 * @param set Borrowed output set of fonts, not NULL.
 * @param dirs A borrowed subdirectory output set, not NULL.
 * @param dir The Borrowing Path of the Catalog UTF-8, not NULL.
 * @param force Sign of forced scanning; Fontconfig contract retained.
 * @param config The borrowed configuration or NULL system-configure.
 * @return FcTrue on success, FcFalse on read error or memory allocation.
 */
FcBool
FcDirScanConfig""",
    )
    replace_source(
        source / "src/fcdir.c",
        "    qsort(files->strs, files->num, sizeof(FcChar8 *), cmpstringp);",
        """    /* Even at zero elements, libc declares the base of qsort as nonnull. */
    if (files->num > 1)
    {
        qsort(files->strs, files->num, sizeof(FcChar8 *), cmpstringp);
    }""",
    )
    replace_source(
        source / "src/fcpat.c",
        "FcPattern *\nFcPatternCreate (void)",
        """/**
 * @brief Creates an empty variable heap pattern with visible LSan referenced.
 * @return Owner of FcPattern or NULL upon OOM; Released via FcPatternDestroy.
 */
FcPattern *
FcPatternCreate (void)""",
    )
    replace_source(
        source / "src/fcpat.c",
        "FcPatternElt *\nFcPatternObjectInsertElt (FcPattern *p, FcObject object)",
        """/**
 * @brief Returns or adds an element of the changeable pattern, maintaining the visibility of the array.
 * @param p Borrowed variable FcPattern, not NULL; The caches are first duplicated by the caller.
 * @param object Internal identifier of Fontconfig property.
 * @return The borrowed element or NULL upon OOM; The next resize may change the address.
 */
FcPatternElt *
FcPatternObjectInsertElt (FcPattern *p, FcObject object)""",
    )
    replace_source(
        source / "src/fcint.h",
        "#define FcPatternElts(p)\tFcOffsetMember(p,elts_offset,FcPatternElt)",
        '''/* Heap patterns store a direct pointer so LSan can see the elements they own.
 * Invariable disk caches retain the original relative representation and ABI. */
#define FcPatternElts(p) \\
    (FcRefIsConst(&(p)->ref) ? FcOffsetMember(p,elts_offset,FcPatternElt) : \\
                             (FcPatternElt *)(p)->elts_offset)''',
    )
    replace_source(
        source / "src/fcpat.c",
        "    p->elts_offset = FcPtrToOffset (p, NULL);",
        "    /* An empty mutable heap pattern has no element array yet. */\n"
        "    p->elts_offset = 0;",
    )
    replace_source(
        source / "src/fcpat.c",
        "\t    p->elts_offset = FcPtrToOffset (p, e);",
        "            /* A direct pointer keeps the array owner visible to LSan. */\n"
        "            p->elts_offset = (intptr_t)e;",
    )


def build_dependency(meson, name, source, directory, prefix, options, sanitize):
    """@brief Configures, collects and establishes dependency only in your prefix.
    @param meson Arguments for launching a fixed Meson without a shell, a non-empty list.
    @param name Addiction name for own build catalog.
    @param source Verified and corrected source dependency.
    @param directory Own working directory with separate source and Ninja build.
    @param prefix Absolutely own installation directory; /usr is not allowed CLI.
    @param options Meson's additional arguments, each with a separate line of the list.
    @param sanitize True includes ASan/UBSan dependency without suppression.
    @return Nothing; any team's failure stops assembly.
    """
    build = directory / (name + "-build")
    command = meson + ["setup"]
    if (build / "build.ninja").exists():
        command += ["--reconfigure"]
    command += [str(build), str(source), "--prefix=" + str(prefix), "--libdir=lib",
                "--buildtype=debugoptimized", "-Db_sanitize=" +
                ("address,undefined" if sanitize else "none")]
    subprocess.run(command + options, check=True)
    subprocess.run(meson + ["compile", "-C", str(build), "-j", "4"], check=True)
    if name == "fontconfig":
        # Own regressions check including reading, rewriting and deleting caches.
        sanitizer_environment = os.environ.copy()
        # Leak detection and stopping UB Required for each dependency test.
        sanitizer_environment["ASAN_OPTIONS"] = "detect_leaks=1"
        sanitizer_environment["UBSAN_OPTIONS"] = "halt_on_error=1:print_stacktrace=1"
        subprocess.run(meson + ["test", "-C", str(build), "--print-errorlogs"],
                       env=sanitizer_environment, check=True)
        # We use /etc/fonts when running, but we never install files there.
        # All I need is a diagnostic DSO: configurations, utilities and caches remain system.
        library_directory = prefix / "lib"
        library_directory.mkdir(parents=True, exist_ok=True)
        for library in (build / "src").glob("libfontconfig.so*"):
            if library.is_file():
                destination = library_directory / library.name
                if destination.exists() or destination.is_symlink():
                    destination.unlink()
                shutil.copy2(library, destination, follow_symlinks=False)
    else:
        subprocess.run(meson + ["install", "-C", str(build), "--no-rebuild"], check=True)
    license_directory = prefix / "share/licenses" / name
    license_directory.mkdir(parents=True, exist_ok=True)
    license_name = "LICENSE" if name == "libdecor" else "COPYING"
    shutil.copy2(source / license_name, license_directory / license_name)


def verify_fontconfig(repository, directory, prefix):
    """@brief Checks live cache, release and mandatory detection of real leak.
    @param repository Project root with tests/diagnostics/fontconfig_lifetime.c.
    @param directory Own working directory for executable file and reports.
    @param prefix Own sanitizer prefix with libfontconfig.so and visible heap links.
    @return Nothing; an exception if LSan Loss of sensitivity or reports false leakage.
    """
    executable = directory / "fontconfig-lifetime"
    flags = shlex.split(subprocess.check_output(
        ["pkg-config", "--cflags", "fontconfig"], text=True))
    # Control uses the same CC, Meson, including the compiler launcher and its arguments.
    compiler = shlex.split(os.environ.get("CC", "cc"))
    subprocess.run(
        compiler + ["-std=c99", "-g", "-fsanitize=address,undefined", "-fno-omit-frame-pointer"] +
        flags + [str(repository / "tests/diagnostics/fontconfig_lifetime.c"),
                 str(prefix / "lib/libfontconfig.so"), "-Wl,-rpath," + str(prefix / "lib"),
                 "-o", str(executable)], check=True)
    # Control of intentional leakage must maintain sensitivity LSan.
    sanitizer_environment = os.environ.copy()
    sanitizer_environment["ASAN_OPTIONS"] = "detect_leaks=1"
    sanitizer_environment["UBSAN_OPTIONS"] = "halt_on_error=1:print_stacktrace=1"
    for mode in ("retain", "release", "leak"):
        result = subprocess.run(
            [str(executable), mode], capture_output=True, text=True,
            env=sanitizer_environment, check=False)
        (directory / ("fontconfig-" + mode + ".log")).write_text(
            result.stdout + result.stderr, encoding="utf-8")
        if mode == "leak":
            if (result.returncode == 0 or "ERROR: LeakSanitizer" not in result.stderr or
                    "probe_pattern" not in result.stderr):
                raise RuntimeError("LSan did not detect the intentional Fontconfig leak")
        elif result.returncode != 0:
            raise RuntimeError("Fontconfig lifetime failed: " + mode)


def verify_libdecor_focus(repository, directory, prefix):
    """@brief Checking out real handlers GTK On removed pointer/touch and other surfaces.
    @param repository Project root with tests/diagnostics/libdecor_focus.c.
    @param directory Own assembly with source code and config.h libdecor.
    @param prefix Own sanitizer prefix; core libdecor not taken from OS.
    @return Nothing; exception in case of violation of ownership or communication to sanitizer.
    """
    source = directory / "libdecor-source"
    build = directory / "libdecor-build"
    packages = ["gtk+-3.0", "wayland-client", "wayland-cursor", "dbus-1"]
    flags = shlex.split(subprocess.check_output(
        ["pkg-config", "--cflags"] + packages, text=True))
    libraries = shlex.split(subprocess.check_output(
        ["pkg-config", "--libs"] + packages, text=True))
    compiler = shlex.split(os.environ.get("CC", "cc"))
    executable = directory / "libdecor-focus"
    # The path to the source is transmitted by include macro to the present GTK-plugin.
    gtk_source_define = '-DTACTIK_LIBDECOR_GTK_SOURCE="' + str(
        source / "src/plugins/gtk/libdecor-gtk.c") + '"'
    command = compiler + [
        "-std=c99", "-g", "-O1", "-D_GNU_SOURCE", "-fsanitize=address,undefined",
        "-fno-omit-frame-pointer", "-ffunction-sections", "-fdata-sections",
        "-Wl,--gc-sections", gtk_source_define, "-I" + str(build),
        "-I" + str(source / "src"), "-I" + str(source / "src/plugins")]
    command += flags + [str(repository / "tests/diagnostics/libdecor_focus.c")]
    command += [str(source / "src" / name) for name in
                ("plugins/common/libdecor-cairo-blur.c", "cursor-settings.c",
                 "os-compatibility.c")]
    command += [str(prefix / "lib/libdecor-0.so"), "-Wl,-rpath," + str(prefix / "lib")]
    command += libraries + ["-lm", "-o", str(executable)]
    subprocess.run(command, check=True)
    # Late callback cannot be successful with UBSan report LSan.
    sanitizer_environment = os.environ.copy()
    sanitizer_environment["ASAN_OPTIONS"] = "detect_leaks=1"
    sanitizer_environment["UBSAN_OPTIONS"] = "halt_on_error=1:print_stacktrace=1"
    result = subprocess.run([str(executable)], capture_output=True, text=True,
                            env=sanitizer_environment, check=False)
    (directory / "libdecor-focus.log").write_text(
        result.stdout + result.stderr + "returncode=" + str(result.returncode) + "\n",
        encoding="utf-8")
    if result.returncode != 0:
        raise RuntimeError("libdecor pointer/touch lifetime regression failed")


def main():
    """@brief Creates runtime or sanitizer prefix with proven Wayland dependencies.
    @return Zero on success; exception on failure of download, fix or build.
    """
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, default=Path("build/wayland-deps"))
    parser.add_argument("--sanitizers", action="store_true",
                        help="Also build LSan-visible Fontconfig for differential diagnostics")
    arguments = parser.parse_args()
    directory = arguments.directory.resolve()
    repository = Path(__file__).resolve().parents[1]
    # Build never installs files in system prefix and does not require root.
    if directory == Path("/") or not directory.is_relative_to(repository / "build"):
        parser.error("--directory must be inside this repository's build directory")
    directory.mkdir(parents=True, exist_ok=True)
    prefix = directory / ("sanitizer-prefix" if arguments.sanitizers else "runtime-prefix")
    specifications = json.loads((Path(__file__).parent / "wayland-deps/sources.json").read_text())
    text_sources = json.loads((Path(__file__).parent / "text-stack/sources.json").read_text())
    meson_source = prepare_source("meson", text_sources["meson"], directory)
    meson = [os.sys.executable, str(meson_source / "meson.py")]
    libdecor = prepare_source("libdecor", specifications["libdecor"], directory)
    patch_libdecor(libdecor)
    build_dependency(meson, "libdecor", libdecor, directory, prefix,
                     ["-Ddemo=false", "-Dgtk=enabled", "-Ddbus=enabled"], arguments.sanitizers)
    if arguments.sanitizers:
        fontconfig = prepare_source("fontconfig", specifications["fontconfig"], directory)
        patch_fontconfig(fontconfig)
        build_dependency(meson, "fontconfig", fontconfig, directory, prefix,
                         ["-Ddoc=disabled", "-Dnls=disabled", "-Dtests=enabled",
                          "-Dtools=disabled", "-Dcache-build=disabled", "--sysconfdir=/etc"], True)
        verify_fontconfig(repository, directory, prefix)
        verify_libdecor_focus(repository, directory, prefix)
    (prefix / "tactik-wayland-deps.json").write_text(
        json.dumps({"libdecor": "0.2.2-tactik-gtk-lifetime2",
                    "fontconfig": "2.15.0-tactik-visible1" if arguments.sanitizers else None,
                    "archives": specifications},
                   indent=4) + "\n", encoding="utf-8")
    print("Application library directory: " + str(prefix / "lib"))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
