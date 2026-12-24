set_config("skyrim_vr", false)
includes("lib/commonlibsse-ng")
set_project("AHHHSkip")
set_version("0.2.0")
set_license("GPL-3.0")
set_languages("c++23")
set_warnings("allextra")
add_rules("mode.debug", "mode.releasedbg")

target("AHHHSkip")
    add_rules("commonlibsse-ng.plugin", {
        name = "AHHHSkip",
        author = "TylorMiranda",
        description = "Skip the opening carriage ride."
    })
    add_files("src/**.cpp")
