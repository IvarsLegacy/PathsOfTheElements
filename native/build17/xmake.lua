-- Skyrim 1.7 beta of Pfade.dll: the same sources against alandtse's CommonLibSSE-NG 22.x (knows 1.7.99 / 1.7.104 and the
-- format-5 Address Library). Used by tools/build17.ps1, which copies this file into its own build folder.
--   COMMONLIB_PATH   checkout of https://github.com/alandtse/CommonLibSSE-NG
set_xmakever('3.0.1')
includes(os.getenv('COMMONLIB_PATH'))

set_project('Pfade')
set_version('1.0.0')
set_languages('c++23')
set_toolset('msvc', 'ninja')
add_rules('mode.release')
add_requires('nlohmann_json', 'simpleini')

target('Pfade')
    add_deps('commonlibsse-ng')
    add_packages('nlohmann_json', 'simpleini')
    add_rules('commonlibsse-ng.plugin', {
        name        = 'Pfade',
        author      = 'LencevioX',
        description = 'Paths of the Elements: classes, a passive tree and elemental damage.'
    })
    -- build17.ps1 copies native/src next to this file: no project folder (and no account name) in __FILE__
    add_files('src/*.cpp')
    add_includedirs('src')
    add_cxxflags('/EHsc', '/utf-8', '/permissive-', '/Zc:preprocessor', '/wd4100', '/wd4189', {force = true})
    -- source file names that end up in the DLL without the folders of whoever builds it
    add_cxxflags('/d1trimfile:' .. os.projectdir():gsub('/', '\\') .. '\\', {force = true})
    add_cxxflags('/d1trimfile:' .. os.getenv('COMMONLIB_PATH'):gsub('/', '\\') .. '\\', {force = true})
    add_defines('PFADE_BUILD17', 'WIN32_LEAN_AND_MEAN', 'NOMINMAX', 'UNICODE', '_UNICODE')
