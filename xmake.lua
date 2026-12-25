-- keep the build machine's folder names out of the released file
add_cxflags("/d1trimfile:" .. os.projectdir():gsub("/", "\\") .. "\\", { force = true })
add_shflags("/PDBALTPATH:ShowAllActiveQuestMarkersOnMap.pdb", { force = true })

-- Visual C++ runtimes older than 14.40 crash on the newer form of std::mutex, so use the older
-- form everywhere, in the libraries too
add_defines("_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR")
add_requireconfs("spdlog", { configs = { cxflags = "-D_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR" } })

-- include subprojects
includes("lib/commonlibob64")

-- set project constants
set_project("ShowAllActiveQuestMarkersOnMap")
set_version("0.9.6")
set_license("GPL-3.0")
set_languages("c++23")
set_warnings("allextra")

-- add common rules
add_rules("mode.debug", "mode.releasedbg")
add_rules("plugin.vsxmake.autoupdate")

-- define targets
target("ShowAllActiveQuestMarkersOnMap")
    add_rules("commonlibob64.plugin", {
        name = "ShowAllActiveQuestMarkersOnMap",
        author = "ShowAllActiveQuestMarkersOnMap",
        description = "Map markers for every current quest",
        -- Addresses come from Address Library, but the layouts of the game's objects are only known
        -- for one version, so let OBSE64 refuse any other. main.cpp checks the version too.
        options = { address_library = true, layout_dependent = false }
    })

    -- add src files
    add_files("src/**.cpp")
    add_headerfiles("src/**.h")
    add_includedirs("src")
    set_pcxxheader("src/pch.h")

-- what can be tested without the game: xmake test
target("tests")
    set_kind("binary")
    set_default(false)
    add_deps("commonlibob64")
    add_files("tests/tests.cpp")
    add_includedirs("src")
    set_pcxxheader("src/pch.h")
    add_tests("all")
