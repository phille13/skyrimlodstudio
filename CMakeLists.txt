cmake_minimum_required(VERSION 3.24)
project(SkyrimLODStudio VERSION 0.11.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

option(BUILD_GUI "Build the Qt desktop application" ON)

# ---------------------------------------------------------------------------
# Qt-free engine: file formats, mesh/atlas algorithms, inspection, data scan.
# ---------------------------------------------------------------------------
add_library(lodengine STATIC
    src/core/BinaryReader.h
    src/core/Compression.h src/core/Compression.cpp
    src/engine/AtlasPacker.h src/engine/AtlasPacker.cpp
    src/engine/MeshSimplifier.h src/engine/MeshSimplifier.cpp
    src/engine/Inspect.h src/engine/Inspect.cpp
    src/engine/DataScan.h src/engine/DataScan.cpp
    src/engine/VirtualFileSystem.h src/engine/VirtualFileSystem.cpp
    src/formats/NifHeader.h src/formats/NifHeader.cpp
    src/formats/NifFile.h src/formats/NifFile.cpp
    src/formats/BsVertexLayout.h src/formats/BsVertexLayout.cpp
    src/formats/BsVertexStream.h src/formats/BsVertexStream.cpp
    src/formats/DdsHeader.h src/formats/DdsHeader.cpp
    src/formats/DdsImage.h src/formats/DdsImage.cpp
    src/formats/BsaArchive.h src/formats/BsaArchive.cpp
)
target_include_directories(lodengine PUBLIC src)
if(MSVC)
  target_compile_options(lodengine PRIVATE /W4 /permissive-)
else()
  target_compile_options(lodengine PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ---------------------------------------------------------------------------
# Desktop application
# ---------------------------------------------------------------------------
if(BUILD_GUI)
  find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)
  qt_add_executable(SkyrimLODStudio WIN32
      src/main.cpp
      src/MainWindow.h src/MainWindow.cpp
      src/ProjectSettings.h
      src/steps/StepPage.h src/steps/StepPage.cpp
      src/steps/GamePage.h src/steps/GamePage.cpp
      src/steps/AssetsPage.h src/steps/AssetsPage.cpp
      src/steps/InspectPage.h src/steps/InspectPage.cpp
      src/steps/GeneratePage.h src/steps/GeneratePage.cpp
  )
  target_link_libraries(SkyrimLODStudio PRIVATE Qt6::Widgets lodengine)
  target_compile_definitions(SkyrimLODStudio PRIVATE APP_VERSION="${PROJECT_VERSION}")
  if(MSVC)
    target_compile_options(SkyrimLODStudio PRIVATE /W4 /permissive- /utf-8)
  else()
    target_compile_options(SkyrimLODStudio PRIVATE -Wall -Wextra)
  endif()

  install(TARGETS SkyrimLODStudio RUNTIME DESTINATION .)

  if(WIN32)
    # Copies the Qt runtime next to the exe so the build folder is runnable as-is.
    get_target_property(_qmake Qt6::qmake IMPORTED_LOCATION)
    get_filename_component(_qt_bin "${_qmake}" DIRECTORY)
    find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${_qt_bin}")
    if(WINDEPLOYQT_EXECUTABLE)
      add_custom_command(TARGET SkyrimLODStudio POST_BUILD
        COMMAND "${WINDEPLOYQT_EXECUTABLE}" --no-translations --no-system-d3d-compiler
                --no-opengl-sw "$<TARGET_FILE:SkyrimLODStudio>"
        COMMENT "Deploying Qt runtime with windeployqt")
    else()
      message(WARNING "windeployqt not found; the exe will need Qt DLLs on PATH.")
    endif()
  endif()
endif()

# ---------------------------------------------------------------------------
# Tests (assertions stay enabled in every configuration)
# ---------------------------------------------------------------------------
include(CTest)
if(BUILD_TESTING)
  foreach(t FormatTests BsVertexLayoutTests BsVertexStreamTests AtlasPackerTests
            MeshSimplifierTests InspectTests DataScanTests CompressionTests BsaTests)
    add_executable(${t} tests/${t}.cpp)
    target_link_libraries(${t} PRIVATE lodengine)
    target_include_directories(${t} PRIVATE tests)
    target_compile_options(${t} PRIVATE $<IF:$<CXX_COMPILER_ID:MSVC>,/UNDEBUG,-UNDEBUG>)
    add_test(NAME ${t} COMMAND ${t})
  endforeach()
endif()
