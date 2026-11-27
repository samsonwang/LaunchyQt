##################################################
# Unit tests (QTest + CTest)
#
# Tests live in <repo>/test/. Each test is a QTest executable that links the
# libraries under test directly, so it exercises the real code rather than a
# copy. QTEST_APPLESS_MAIN is used throughout: the tested code is headless
# (QtCore logic), so no QApplication is needed.
#
# Output layout: test executables are NOT dumped into the app run tree
# (build/bin/<Config>) where Launchy.exe and its Qt DLLs live. Each test lands
# in its own self-contained directory (build/test/<Config>) together with the
# DLLs it needs to run -- PluginInterface.dll plus the Qt5Core/Qt5Test DLLs. This keeps
# the app tree clean (a release archive can `*` it without excluding test
# artifacts) and lets a test run without the app tree on PATH.
#
# CTest integration:
#   enable_testing() + add_test() register each executable with CTest, so
#   `ctest` (or `ctest --test-dir build`) runs them all and reports pass/fail.
#
# Adding a new test:
#   1. drop a Test<Name>.cpp here (it must end by including its own .moc)
#   2. add one line below:  launchy_add_test(TestName)
#   The helper names the executable, sets its output dir, links Qt::Test + the
#   libraries under test, makes the test depend on the shared runtime-DLL target,
#   and registers the CTest case.

find_package (Qt${QT_MAJOR_VERSION} COMPONENTS Test REQUIRED)

enable_testing ()

# --- runtime DLLs every test needs (copied ONCE) ---
#
# Every test executable lands in the same build/test/<Config> directory, so the
# three DLLs a test needs at run time are shared by all of them. Copying them
# from a POST_BUILD step on each test would repeat the identical three copies
# once per test target (21x) into one directory; instead a single target does it
# and every test depends on it. copy_if_different keeps the repeated runs cheap.
if (WIN32)
    # Qt5Test_DIR is <prefix>/lib/cmake/Qt5Test, so ../../.. is <prefix>.
    get_filename_component (_qt_bin "${Qt5Test_DIR}/../../.." ABSOLUTE)
    set (_qt_bin "${_qt_bin}/bin")

    set (_qt_test_dll "${_qt_bin}/Qt5Test$<$<CONFIG:Debug>:d>.dll")
    set (_qt_core_dll "${_qt_bin}/Qt5Core$<$<CONFIG:Debug>:d>.dll")

    # Same directory the tests are routed to below.
    set (_launchy_test_dir "${CMAKE_BINARY_DIR}/test/$<CONFIG>")

    add_custom_target (launchy_test_runtime
        COMMAND ${CMAKE_COMMAND} -E make_directory "${_launchy_test_dir}"
        # PluginInterface.dll is a build product (SHARED lib under test), the two
        # Qt DLLs are not: Qt5Core.dll is what every test imports, Qt5Test.dll is
        # only ever deployed into the app tree, so both are taken from the Qt
        # installation the build found.
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:PluginInterface>" "${_launchy_test_dir}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${_qt_core_dll}" "${_launchy_test_dir}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${_qt_test_dll}" "${_launchy_test_dir}"
        COMMENT "copy PluginInterface.dll + Qt5Core.dll + Qt5Test.dll next to the test"
        VERBATIM)
endif ()

# --- helper to declare a QTest executable + its CTest case ---
#
# Any extra arguments are .cpp files from src/Launchy that the test compiles
# into itself. The application is one executable, so a Launchy-side unit can
# only be exercised headless by building it into the test binary:
#
#   launchy_add_test (TestFileSearch ${SRC_DIR}/Launchy/FileSearch.cpp)
function (launchy_add_test test_name)
    add_executable (${test_name} ${test_name}.cpp ${ARGN})

    # Route the test exe (and its .pdb) into build/test/<Config>, away from the
    # app run tree in build/bin/<Config>. CMAKE_RUNTIME_OUTPUT_DIRECTORY is
    # global and would also move the app targets, so this is set per-target.
    set_target_properties (${test_name} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/test/$<CONFIG>")

    # Automoc is on globally (AUTOMOC), but Qt's default macro includes the
    # .moc directly, so it must exist before compile. AUTOMOC handles the
    # Q_OBJECT header case; for the "include the .moc" pattern Qt ships, the
    # .moc is produced automatically too. Nothing to do here beyond AUTOMOC.
    target_include_directories (${test_name}
        PRIVATE ${SRC_DIR}
        PRIVATE ${DEPS_DIR})

    # A test carrying a Launchy-side unit also needs that unit's own headers and
    # the platform seam, which the app side asks directly (FileSearch looks up
    # the network neighbourhood). The seam is Qt Core only, so this keeps the
    # test headless: no Qt GUI DLL has to sit next to the executable.
    if (ARGN)
        target_include_directories (${test_name} PRIVATE ${SRC_DIR}/Launchy)
        target_link_libraries (${test_name} PRIVATE LaunchyPlatform)
    endif ()

    target_link_libraries (${test_name}
        PRIVATE Qt${QT_MAJOR_VERSION}::Test
        PRIVATE LaunchyCore
        PRIVATE PluginInterface)

    # The three runtime DLLs this test needs (PluginInterface.dll, Qt5Core.dll,
    # Qt5Test.dll) sit in the shared test directory; launchy_test_runtime puts
    # them there once for all tests, so this only orders the test after it.
    if (TARGET launchy_test_runtime)
        add_dependencies (${test_name} launchy_test_runtime)
    endif ()

    add_test (NAME ${test_name} COMMAND ${test_name})
endfunction ()

##################################################
# Tests
launchy_add_test (TestCatalogItem)
launchy_add_test (TestCatalogSearch)
launchy_add_test (TestCatalogFast)
launchy_add_test (TestCatalogSlow)
launchy_add_test (TestInputDataList)
launchy_add_test (TestCommandHistory)
launchy_add_test (TestSettingsManager)
launchy_add_test (TestStartupOption)
launchy_add_test (TestPluginRegistry)
launchy_add_test (TestPlatform)
# The one test that exercises the seam itself: platform() and the inert fallback
# both belong to the platform library, so this test links it.
target_link_libraries (TestPlatform PRIVATE LaunchyPlatform)
launchy_add_test (TestEnvPath)
# Same reason: compactEnvironmentPath() is a platform-library unit (it is what
# PlatformWin::defaultCatalogDirectories() folds its paths with), so the test
# links the library instead of compiling the .cpp a second time.
target_link_libraries (TestEnvPath PRIVATE LaunchyPlatform)
launchy_add_test (TestOptionItem)
# Compile-time only: the test asserts the stored proxy type against the
# QNetworkProxy enumerator, and an enumerator leaves no symbol behind -- the
# binary does not import Qt5Network.dll (same reasoning as LaunchyCore).
target_link_libraries (TestOptionItem PRIVATE Qt${QT_MAJOR_VERSION}::Network)
launchy_add_test (TestVersionTag)
launchy_add_test (TestCatalogSchedule)
launchy_add_test (TestInputData)
launchy_add_test (TestPluginInfo)
launchy_add_test (TestRuntime)
launchy_add_test (TestLogger)
launchy_add_test (TestUnicodeTable)
launchy_add_test (TestCatalogBuilder)

# Application units: no library holds them, so the test compiles the .cpp it
# needs. FileSearch is the only search stage outside the catalogs; MemProfiler is
# the process-wide facility every other file calls. Logger used to be listed here
# too -- it moved to LaunchyCore (pure Qt Core), so TestLogger now links the real
# module like every other test instead of compiling a copy.
launchy_add_test (TestFileSearch ${SRC_DIR}/Launchy/FileSearch.cpp)
launchy_add_test (TestMemProfiler ${SRC_DIR}/Launchy/MemProfiler.cpp)
# The plugin's Windows half (SDK DLL, IPC) is not testable headless; the mapping
# it feeds is, so the test compiles EverythingQuery.cpp into itself.
launchy_add_test (TestEverything ${SRC_DIR}/Plugins/Everything/EverythingQuery.cpp)
# The live half: loads the SDK DLL and asks a running Everything client. Both are
# optional on a machine, so the test skips (not fails) when either is missing.
launchy_add_test (TestEverythingLive
    ${SRC_DIR}/Plugins/Everything/EverythingApi.cpp
    ${SRC_DIR}/Plugins/Everything/EverythingQuery.cpp)
# The lock and the request channel are the only pieces of the maintenance
# command that can be exercised headless: neither touches QApplication, so both
# compile into the test as plain Qt Core units.
launchy_add_test (TestCatalogUpdateChannel
    ${SRC_DIR}/Launchy/CatalogLock.cpp
    ${SRC_DIR}/Launchy/CatalogUpdateChannel.cpp)

##################################################
# PluginPy: tested from python, not from C++
#
# launchy.pyd IS a python extension module -- its whole surface (the CatItem and
# Plugin bindings, launchy_util) only exists inside an interpreter, so no C++
# test can reach it. The interpreter is the one cmake found, which is the same
# 3.6.8 the .pyd is built against (src/CMakeLists.txt enforces it), and it is
# pointed at the application tree: that is where launchy.pyd, the Qt DLLs it
# links against and the deployed plugins live.
add_test (NAME TestPluginPy
    COMMAND ${Python_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/TestPluginPy.py
            $<TARGET_FILE_DIR:Launchy>)

# The application tree only becomes runnable after windeployqt (CI runs ctest
# before that), so a missing Qt runtime there is an unprepared tree, not a
# failing test. The script exits 77 for that and ctest reports it as skipped.
set_tests_properties (TestPluginPy PROPERTIES SKIP_RETURN_CODE 77)

##################################################
# PluginPy: the C++ side of a python plugin
#
# PluginLoader and PluginWrapper::msg only exist with an interpreter
# in the process, so this test links PluginPy and carries its own copy of the
# runtime -- the same self-contained layout as the other tests: python36.dll,
# python/launchy.pyd and python/launchy_util.py land next to the test executable.
# No Qt5Gui.dll / Qt5Widgets.dll: PluginPy is Qt Core only (see
# src/CMakeLists.txt), and launchy_add_test already copies Qt5Core.dll.
launchy_add_test (TestPluginPyLoader)
target_link_libraries (TestPluginPyLoader PRIVATE PluginPy)
target_include_directories (TestPluginPyLoader PRIVATE ${SRC_DIR}/PluginPy)

if (NOT EXISTS "${Python_ROOT_DIR}/python36.dll")
    message (FATAL_ERROR "python36.dll not found in ${Python_ROOT_DIR}; pass "
        "-DPython_ROOT_DIR=<3.6.8 install> (see the Python section of "
        "src/CMakeLists.txt)")
endif ()
# The home reaches the test as a compile definition, i.e. as a C string literal,
# so it must not contain backslashes: the compiler reads
# "C:\hostedtoolcache\...\3.6.8\x64" as escape sequences (\h, \3, \x64) and hands
# the interpreter a path that does not exist -- Py_Initialize then dies with
# "No module named 'encodings'" and the process aborts (0xC0000409) before a
# single assertion, which is exactly how CI used to fail. TO_CMAKE_PATH turns
# C:\ and C:/ into the same forward-slashed form the interpreter accepts on
# Windows.
file (TO_CMAKE_PATH "${Python_ROOT_DIR}" _launchy_test_python_home)
target_compile_definitions (TestPluginPyLoader PRIVATE
    "LAUNCHY_TEST_PYTHON_HOME=\"${_launchy_test_python_home}\"")

add_custom_command (TARGET TestPluginPyLoader POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:TestPluginPyLoader>/python"
    # The module and its helper: PluginLoader puts <exe dir>/python on sys.path
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:PluginPy>" "$<TARGET_FILE_DIR:TestPluginPyLoader>/python/launchy.pyd"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${SRC_DIR}/PluginPy/launchy_util.py" "$<TARGET_FILE_DIR:TestPluginPyLoader>/python"
    # PluginPy.dll itself and the interpreter it embeds. Its only Qt import is
    # Qt5Core.dll, which the helper above already copies.
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:PluginPy>" "$<TARGET_FILE_DIR:TestPluginPyLoader>"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${Python_ROOT_DIR}/python36.dll" "$<TARGET_FILE_DIR:TestPluginPyLoader>"
    COMMENT "copy PluginPy + python36.dll next to the test")
