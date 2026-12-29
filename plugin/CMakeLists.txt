# LOAF BREAKER VST: the plugin (VST3, Standalone; AU on a Mac). JUCE from JUCE_DIR (a checkout) or fetched.
cmake_minimum_required(VERSION 3.22)
# (28 Dec 2026) its number, said once: ./version.sh works it out and the workflow gives it here, -DLB_VERSION=0.9.139 for a release, 0.9.139-test175 for a TEST;
# built by hand: ../VERSION's and DEV. The bundles, a DAW's list, the window's ABOUT and the installers all have it from here (it was 0.1.0 everywhere until then).
# -DLB_FIRMWARE: the FM-1's firmware inside (1.0.1); -DLB_BUILD: the commit it was built from
if(NOT DEFINED LB_VERSION)
    file(STRINGS ../VERSION LB_VERSION LIMIT_COUNT 1)
    string(APPEND LB_VERSION "-dev")
endif()
if(NOT LB_VERSION MATCHES "^([0-9]+\\.[0-9]+\\.[0-9]+)(-([a-z]+)([0-9]*))?$")
    message(FATAL_ERROR "LB_VERSION \"${LB_VERSION}\": 0.9.139, or 0.9.139-test175")
endif()
set(LB_NUMBER "${CMAKE_MATCH_1}")
string(TOUPPER "${CMAKE_MATCH_3} ${CMAKE_MATCH_4}" LB_TEST)      # ("TEST 175", "DEV"; empty for a release)
string(STRIP "${LB_TEST}" LB_TEST)
project(LoafBreakerVST VERSION ${LB_NUMBER})
set(CMAKE_CXX_STANDARD 20)
# Windows: the C++ runtime inside the plugin (28 Dec 2026), so that a PC needs nothing else installed; before JUCE, which must have the same
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.6 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()
set(FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND FORMATS AU)
endif()
# (28 Dec 2026) -DLB_OWN=ON: FLEXOR's own plugin, beside everybody's in a DAW (its core built with LB_BIGX=1: what the CUSTOM BLACK has). Never on main nor release
option(LB_OWN "FLEXOR's own edition" OFF)
if(LB_OWN)
    set(LB_NAME "LOAF BREAKER BLACK")
    set(LB_CODE Lbbk)
    set(LB_BUNDLE com.FLEXOR.LoafBreakerBlack)   # (a Mac tells two programs apart by it; the public one keeps the name it always had)
else()
    set(LB_NAME "LOAF BREAKER")
    set(LB_CODE Lbrk)
    set(LB_BUNDLE com.FLEXOR.LoafBreaker)
endif()
set(LB_SOURCE "https://github.com/FLEXOR-R/loaf-breaker-vst")
configure_file(Source/AboutBuild.h.in "${CMAKE_CURRENT_BINARY_DIR}/made/AboutBuild.h" @ONLY)   # (a header of its own: a new number compiles the ABOUT again, not the window)
juce_add_plugin(LoafBreaker
    COMPANY_NAME "FLEXOR"
    COMPANY_WEBSITE "${LB_SOURCE}"
    BUNDLE_ID ${LB_BUNDLE}
    PLUGIN_MANUFACTURER_CODE Flxr
    PLUGIN_CODE ${LB_CODE}
    PRODUCT_NAME "${LB_NAME}"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Drum
    ICON_BIG Resources/icon.png          # (26 Nov 2026, FLEXOR: "le personnage du VST soit l'icone du .exe": the LOAF LORD)
    ICON_SMALL Resources/icon_small.png
    FORMATS ${FORMATS})
juce_add_binary_data(LoafAssets SOURCES Resources/BarlowCondensed-Medium.ttf Resources/BarlowCondensed-SemiBold.ttf
    Resources/BarlowCondensed-Bold.ttf Resources/loaflord_face.png Resources/loafbreaker_name.png)
target_sources(LoafBreaker PRIVATE Source/Core.cpp Source/Fm1Link.cpp Source/Fm1Desk.cpp Source/Fm1Ctl.cpp Source/PluginProcessor.cpp Source/Silent.cpp Source/PluginEditor.cpp Source/XMode.cpp
    Source/Ui.cpp Source/KeyMap.cpp
        Source/Exchange.cpp
    Source/HostSide.cpp Source/Library.cpp Source/Hear.cpp Source/Exporter.cpp Source/Fm1State.cpp Source/Fm1Ear.cpp Source/Fm1Live.cpp Source/OwnBreaks.cpp Source/BreakCut.cpp Source/XModel.cpp)
# the one window's parts (28 Dec 2026), a file each: taken by themselves
file(GLOB WIN_PARTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Source/win/*.cpp")
target_sources(LoafBreaker PRIVATE ${WIN_PARTS})
target_include_directories(LoafBreaker PRIVATE ../core "${CMAKE_CURRENT_BINARY_DIR}/made")
target_compile_definitions(LoafBreaker PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_COREGRAPHICS_RENDER_WITH_MULTIPLE_PAINT_CALLS=1)   # (a Mac: each piece that changed painted by itself, not the whole ground between two of them)
target_link_libraries(LoafBreaker PRIVATE LoafAssets juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# (28 Dec 2026) -DLB_CLAP=ON: a CLAP too, target LoafBreaker_CLAP (Bitwig, Reaper, FL Studio ..). JUCE 9 makes none: clap-juce-extensions does, over the same processor (the same
# project, the same settings' ids as the VST3's). Off: no package has it. CLAP_DIR: a checkout, with its submodules. Its folder is LOAF BREAKER/, the core and the breaks beside it.
option(LB_CLAP "A CLAP besides the VST3" OFF)
if(LB_CLAP)
    if(DEFINED CLAP_DIR)
        add_subdirectory(${CLAP_DIR} clap-juce-extensions EXCLUDE_FROM_ALL)
    else()
        include(FetchContent)
        FetchContent_Declare(clap-juce-extensions GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git GIT_TAG b37119e4ddf7da3cc386370ae51831c6b37c0333)
        FetchContent_MakeAvailable(clap-juce-extensions)
    endif()
    clap_juce_extensions_plugin(TARGET LoafBreaker CLAP_ID "${LB_BUNDLE}" CLAP_FEATURES instrument "drum-machine" stereo
        CLAP_MANUAL_URL "https://flexor-r.github.io/loaf-breaker/manual/" CLAP_SUPPORT_URL "${LB_SOURCE}/issues")
    # the CLAP beside the VST3 (Test/ClapTest.cpp): lbclap PATH.vst3 PATH.clap: the same settings, one's project opened by the other
    juce_add_console_app(lbclap PRODUCT_NAME "lbclap")
    target_sources(lbclap PRIVATE Test/ClapTest.cpp)
    target_compile_definitions(lbclap PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(lbclap PRIVATE clap-core juce::juce_audio_processors juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
endif()

# the host's check (Test/HostTest.cpp): lbtest PATH.vst3 OUT.wav
juce_add_console_app(lbtest PRODUCT_NAME "lbtest")
target_sources(lbtest PRIVATE Test/HostTest.cpp)
target_compile_definitions(lbtest PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(lbtest PRIVATE juce::juce_audio_processors juce::juce_audio_formats juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags)

# a project's sound through a built plugin, to compare two builds to the sample (Test/RenderTest.cpp): lbrender PATH.vst3 PROJECT|- OUT.f32
juce_add_console_app(lbrender PRODUCT_NAME "lbrender")
target_sources(lbrender PRIVATE Test/RenderTest.cpp)
target_compile_definitions(lbrender PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(lbrender PRIVATE juce::juce_audio_processors juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)

# the processor itself, played while its history and its projects go through it (Test/SafeTest.cpp): lbsafe [seed] [gestures], the core beside it
juce_add_console_app(lbsafe PRODUCT_NAME "lbsafe")
target_sources(lbsafe PRIVATE Test/SafeTest.cpp)
target_include_directories(lbsafe PRIVATE ../core $<TARGET_PROPERTY:LoafBreaker,INCLUDE_DIRECTORIES>)
target_compile_definitions(lbsafe PRIVATE $<TARGET_PROPERTY:LoafBreaker,COMPILE_DEFINITIONS>)
target_link_libraries(lbsafe PRIVATE LoafBreaker)

# the plugin's parts one by one (Test/Parts.h): lbparts [all | serve | host | daw | library | export | breaks], the core and the bank beside it
juce_add_console_app(lbparts PRODUCT_NAME "lbparts")
target_sources(lbparts PRIVATE Test/PartsMain.cpp Test/PartServe.cpp Test/PartHost.cpp Test/PartDaw.cpp Test/PartLibrary.cpp Test/PartExport.cpp Test/PartBreaks.cpp)
target_include_directories(lbparts PRIVATE ../core $<TARGET_PROPERTY:LoafBreaker,INCLUDE_DIRECTORIES>)
target_compile_definitions(lbparts PRIVATE $<TARGET_PROPERTY:LoafBreaker,COMPILE_DEFINITIONS>)
target_link_libraries(lbparts PRIVATE LoafBreaker)

# the one window's parts opened, driven by a mouse and pictured (Test/Win.h): lbwin [NAME [DIR]], the core and the bank beside it. Each Test/Win*.cpp puts itself in the list
file(GLOB WIN_TESTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Test/Win*.cpp")
juce_add_console_app(lbwin PRODUCT_NAME "lbwin")
target_sources(lbwin PRIVATE ${WIN_TESTS})
target_include_directories(lbwin PRIVATE ../core $<TARGET_PROPERTY:LoafBreaker,INCLUDE_DIRECTORIES>)
target_compile_definitions(lbwin PRIVATE $<TARGET_PROPERTY:LoafBreaker,COMPILE_DEFINITIONS>)
target_link_libraries(lbwin PRIVATE LoafBreaker)
if(NOT MSVC)   # (WinFm1.cpp's pretended FM-1, as lblink's below)
    target_sources(lbwin PRIVATE Test/Fm1Pretend.c)
    target_compile_definitions(lbwin PRIVATE LB_FM1_PRETEND=1)
else()
    target_sources(lbwin PRIVATE Test/Fm1None.c)
endif()
if(NOT MSVC)                             # (the FM-1's own effects, to hold their pictures against: Test/CurvesEngine.c)
    target_sources(lbwin PRIVATE Test/CurvesEngine.c)
    target_compile_definitions(lbwin PRIVATE LB_CURVES_ENGINE=1)
    set_source_files_properties(Test/CurvesEngine.c PROPERTIES COMPILE_OPTIONS "-std=gnu99;-w"
        INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/../firmware/base/include;${CMAKE_CURRENT_SOURCE_DIR}/../firmware/app;${CMAKE_CURRENT_SOURCE_DIR}/../firmware/app/dsp"
        COMPILE_DEFINITIONS "PLAT_HOST;LB_BIG=1;LB_BIGX=0")
endif()

# the exchange with an FM-1, against a pretended one that runs the machine's own transfer code (Test/LinkTest.cpp, Fm1Pretend.c): lblink FM1.bak, the
# core beside it (that code is for gcc and clang)
if(NOT MSVC)
    juce_add_console_app(lblink PRODUCT_NAME "lblink")
    target_sources(lblink PRIVATE Test/LinkTest.cpp Test/Fm1Pretend.c)
    set_source_files_properties(Test/Fm1Pretend.c PROPERTIES COMPILE_OPTIONS "-std=gnu99;-w"
        INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/../firmware/base/include;${CMAKE_CURRENT_SOURCE_DIR}/../firmware/app;${CMAKE_CURRENT_SOURCE_DIR}/../firmware/app/dsp")
    target_include_directories(lblink PRIVATE ../core $<TARGET_PROPERTY:LoafBreaker,INCLUDE_DIRECTORIES>)
    target_compile_definitions(lblink PRIVATE $<TARGET_PROPERTY:LoafBreaker,COMPILE_DEFINITIONS>)
    target_link_libraries(lblink PRIVATE LoafBreaker)
endif()
