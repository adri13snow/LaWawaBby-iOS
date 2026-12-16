cmake_minimum_required(VERSION 3.21)

project(LaWawaBby
    VERSION 1.1.0
    DESCRIPTION "LaWawaBby - NIGHT DRIVE - Artista de SasaRecords"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(IOS)
    enable_language(OBJCXX)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    QuickControls2
    QuickLayouts
    QuickDialogs2
    Multimedia
    ShaderTools
)

qt_standard_project_setup(REQUIRES 6.5)   # activa AUTOMOC/AUTORCC


# --- Singletons QML (Theme y Controller se usan sin instanciarlos) -----------
set_source_files_properties(
    qml/Theme.qml
    qml/Controller.qml
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE
)

qt_add_executable(LaWawaBby
    src/main.cpp
    src/audio/AudioEngine.cpp
    src/audio/AudioEngine.h
    src/audio/Dsp.h
    src/audio/Spectrum.h
    src/library/LibraryModel.cpp
    src/library/LibraryModel.h
    src/platform/DeviceInsets.cpp
    src/platform/DeviceInsets.h
)

# Fuente opcional: si dejas assets/fonts/Orbitron-Bold.ttf se empaqueta sola.
file(GLOB ND_FONTS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS assets/fonts/*.ttf)

# --- Ficheros QML --------------------------------------------------------------
# En el disco están ordenados en carpetas, pero dentro del módulo QML se empaquetan
# TODOS al mismo nivel (alias). Así Qt 6.8+ los encuentra sin necesitar qmldir por carpeta.
set(ND_QML_FILES
    qml/Main.qml
    qml/Theme.qml
    qml/Controller.qml
    qml/components/NeonFrame.qml
    qml/components/NeonButton.qml
    qml/components/HoldPad.qml
    qml/components/Icon.qml
    qml/components/GridRoad.qml
    qml/components/Visualizer.qml
    qml/components/RadialVisualizer.qml
    qml/components/Oscilloscope.qml
    qml/components/WaveSeek.qml
    qml/components/NeonSlider.qml
    qml/components/XYPad.qml
    qml/components/NavBar.qml
    qml/components/SplashIntro.qml
    qml/components/MiniPlayer.qml
    qml/screens/HomeScreen.qml
    qml/screens/DriveScreen.qml
    qml/screens/FxLabScreen.qml
    qml/screens/GarageScreen.qml
)
foreach(f IN LISTS ND_QML_FILES)
    get_filename_component(_n ${f} NAME)
    set_source_files_properties(${f} PROPERTIES QT_RESOURCE_ALIAS ${_n})
endforeach()

qt_add_qml_module(LaWawaBby
    URI LaWawaBby
    VERSION 1.0
    QML_FILES
        ${ND_QML_FILES}
    RESOURCES
        ${ND_FONTS}
        assets/images/burbuja.png
)

# Shader del visualizador (se compila a .qsb dentro del módulo QML)
qt_add_shaders(LaWawaBby "shaders"
    PREFIX "/qt/qml/LaWawaBby"
    BASE shaders
    FILES shaders/radial.frag
)

# Música incluida. Android: ponla en android/assets/music (entra sola en el APK, sin rcc).
# iOS y escritorio: en assets/music.
file(GLOB ND_MUSIC RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS
    assets/music/*.mp3 assets/music/*.m4a assets/music/*.flac assets/music/*.wav assets/music/*.ogg)
if(ND_MUSIC AND NOT ANDROID)
    qt_add_resources(LaWawaBby "music" PREFIX "/music" BASE assets/music FILES ${ND_MUSIC})
endif()

target_include_directories(LaWawaBby PRIVATE src/audio src/library src/platform)

target_link_libraries(LaWawaBby PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Multimedia
)

set_target_properties(LaWawaBby PROPERTIES
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE_GUI_IDENTIFIER "com.lawawa.bby"
    MACOSX_BUNDLE_BUNDLE_NAME "LaWawaBby"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
)

# --- Android -----------------------------------------------------------------
if(ANDROID)
    # Salida de audio con Oboe. La primera configuración lo descarga de GitHub.
    include(FetchContent)
    FetchContent_Declare(oboe
        GIT_REPOSITORY https://github.com/google/oboe.git
        GIT_TAG        1.11.2
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(oboe)
    target_sources(LaWawaBby PRIVATE src/platform/OboeOutput.cpp src/platform/OboeOutput.h)
    target_include_directories(LaWawaBby PRIVATE src/platform)
    target_compile_definitions(LaWawaBby PRIVATE ND_USE_OBOE)
    target_link_libraries(LaWawaBby PRIVATE oboe)

    set_property(TARGET LaWawaBby PROPERTY QT_ANDROID_PACKAGE_NAME "com.lawawa.bby")
    set_property(TARGET LaWawaBby PROPERTY QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}")
    set_property(TARGET LaWawaBby PROPERTY QT_ANDROID_VERSION_CODE 2)
    set_property(TARGET LaWawaBby PROPERTY QT_ANDROID_MIN_SDK_VERSION 26)
    # Icono de la app (android/res). QT_ANDROID_APP_ICON necesita Qt 6.9 o superior.
    if(Qt6_VERSION VERSION_LESS 6.9)
        message(WARNING "El icono de Android necesita Qt 6.9 o superior (tienes ${Qt6_VERSION}).")
    endif()
    set_property(TARGET LaWawaBby PROPERTY QT_ANDROID_APP_ICON "@mipmap/ic_launcher")
    set_property(TARGET LaWawaBby PROPERTY QT_ANDROID_PACKAGE_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/android)
endif()

# --- iOS ---------------------------------------------------------------------
# Generar el proyecto (en un Mac con Xcode y el kit de Qt para iOS): ver ios/README.md
if(IOS)
    target_sources(LaWawaBby PRIVATE src/platform/AudioSession_ios.mm src/platform/IosPlatform.h)
    set_source_files_properties(src/platform/AudioSession_ios.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")

    # Icono de la app
    set(ND_ASSETS ${CMAKE_CURRENT_SOURCE_DIR}/ios/Assets.xcassets)
    target_sources(LaWawaBby PRIVATE ${ND_ASSETS})
    set_source_files_properties(${ND_ASSETS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)

    target_link_libraries(LaWawaBby PRIVATE "-framework AVFoundation" "-framework UIKit")

    # Qt 6.8 enlaza por defecto el backend FFmpeg de Multimedia. En iOS (Qt estático) ese plugin
    # no trae las bibliotecas libav*/libsw*, y el enlazado falla con cientos de símbolos "av_*".
    # Se excluye FFmpeg y se queda el backend nativo de Apple (AVFoundation), que ya se enlaza
    # por defecto y cubre QAudioDecoder, QAudioSink y QMediaDevices, que es lo que usa la app.
    # Limitación: AVFoundation no decodifica OGG (WAV, FLAC, MP3, M4A y AAC sí).
    qt_import_plugins(LaWawaBby EXCLUDE Qt6::QFFmpegMediaPlugin)
    set_target_properties(LaWawaBby PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/ios/Info.plist.in"
        QT_IOS_LAUNCH_SCREEN "${CMAKE_CURRENT_SOURCE_DIR}/ios/LaunchScreen.storyboard"
        XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME "AppIcon"
        XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2"
        # Qt 6.8 y posteriores ya exigen iOS 16 como mínimo.
        XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET "16.0"
    )
    # Pon aquí tu equipo de Apple para firmar (o pásalo con
    # -DCMAKE_XCODE_ATTRIBUTE_DEVELOPMENT_TEAM=XXXXXXXXXX al configurar):
    # set_target_properties(LaWawaBby PROPERTIES XCODE_ATTRIBUTE_DEVELOPMENT_TEAM "XXXXXXXXXX")
endif()

# --- Pruebas del DSP (sin Qt):  cmake -DND_BUILD_TESTS=ON ... ----------------
option(ND_BUILD_TESTS "Compilar pruebas del DSP" OFF)
if(ND_BUILD_TESTS)
    add_executable(dsp_test tests/dsp_test.cpp)
    target_include_directories(dsp_test PRIVATE src/audio)
endif()
