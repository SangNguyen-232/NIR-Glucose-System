"""Keep the ESP32 linker map path readable in Windows response files."""

import os

Import("env")  # noqa: F821 - supplied by PlatformIO


def use_relative_map_path(build):
    root = build.subst("$PROJECT_DIR")
    if os.name != "nt" or root.isascii():
        return
    # GNU ld can misread a non-ASCII project path in a long command's @file.
    directory = os.path.relpath(build.subst("$BUILD_DIR"), root).replace("\\", "/")
    flags = build["LINKFLAGS"]
    for index, flag in enumerate(flags):
        if str(flag).startswith("-Wl,-Map="):
            flags[index] = f'-Wl,-Map="{directory}/${{PROGNAME}}.map"'


use_relative_map_path(env)  # noqa: F821
