# Shared Example Files

Each component example has its own `main`. It passes the title and scene construction function to the [shared application loop](component_app.c). The [header](component_example.h) declares the launch function and size settings in DIP.

This directory also contains shared SDL scenes for C and C++, smoke test code, the Windows manifest, and source BMP and GIF images. CMake embeds the images in applications that load them from memory.

[Example catalog](../readme.md)
