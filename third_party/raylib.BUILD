load("@rules_cc//cc:defs.bzl", "cc_library")

cc_library(
    name = "raylib",
    srcs = glob(
        ["src/*.c"],
        exclude = [
            "src/rglfw.c",
            "src/rcore_*.c",
        ],
    ) + ["src/rglfw.c"],
    hdrs = glob(["src/*.h"]),
    copts = [
        "-DPLATFORM_DESKTOP",
        "-DGRAPHICS_API_OPENGL_33",
    ] + select({
        "@platforms//os:macos": [
            "-std=c99",
            "-ObjC",
            "-D_GLFW_COCOA",
            "-DGRAPHICS_API_OPENGL_33",
        ],
        "@platforms//os:windows": [
            "-D_GLFW_WIN32",
            "-DGRAPHICS_API_OPENGL_33",
        ],
        "//conditions:default": [
            "-std=c99",
            "-D_GLFW_X11",
            "-DGRAPHICS_API_OPENGL_21",
        ],
    }),
    includes = [
        "src",
        "src/external/glfw/include",
    ],
    linkopts = select({
        "@platforms//os:macos": [
            "-framework", "CoreVideo",
            "-framework", "IOKit",
            "-framework", "Cocoa",
            "-framework", "GLUT",
            "-framework", "OpenGL",
        ],
        "@platforms//os:windows": [
            "-DEFAULTLIB:opengl32.lib",
            "-DEFAULTLIB:gdi32.lib",
            "-DEFAULTLIB:winmm.lib",
            "-DEFAULTLIB:user32.lib",
            "-DEFAULTLIB:shell32.lib",
        ],
        "//conditions:default": [
            "-lGL",
            "-lm",
            "-lpthread",
            "-ldl",
            "-lrt",
            "-lX11",
        ],
    }),
    textual_hdrs = glob(
        [
            "src/platforms/*.c",
            "src/external/**/*.c",
            "src/external/**/*.h",
        ],
        allow_empty = True,
    ),
    visibility = ["//visibility:public"],
)
