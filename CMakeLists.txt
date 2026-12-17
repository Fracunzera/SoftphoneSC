cmake_minimum_required(VERSION 3.16)
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" SOFTPHONE_VER LIMIT_COUNT 1)
project(SoftphoneSC VERSION ${SOFTPHONE_VER} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# URL del servidor de aprovisionamiento que queda fija en el programa.
# Ej.: cmake -S . -B build -DSOFTPHONE_PROV_URL=http://192.168.1.10:8080
set(SOFTPHONE_PROV_URL "" CACHE STRING "URL del servidor de aprovisionamiento")

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)

# ---------------------------------------------------------------- PJSIP
if(MSVC)
    # Windows + Visual Studio: PJSIP compilado con pjproject-vs14.sln (pjproject-vs14.sln, Release x64)
    set(PJSIP_ROOT "" CACHE PATH "Carpeta de pjproject compilado con Visual Studio")
    if(NOT PJSIP_ROOT)
        message(FATAL_ERROR "Indicá -DPJSIP_ROOT=C:/ruta/a/pjproject")
    endif()
    file(GLOB PJSIP_LIB "${PJSIP_ROOT}/lib/libpjproject-*-Release.lib")
    if(NOT PJSIP_LIB)
        message(FATAL_ERROR "No encontré libpjproject-*-Release.lib en ${PJSIP_ROOT}/lib")
    endif()
    set(PJSIP_INCLUDES
        ${PJSIP_ROOT}/pjlib/include ${PJSIP_ROOT}/pjlib-util/include
        ${PJSIP_ROOT}/pjnath/include ${PJSIP_ROOT}/pjmedia/include
        ${PJSIP_ROOT}/pjsip/include)
    set(PJSIP_LIBS ${PJSIP_LIB} ws2_32 ole32 dsound winmm iphlpapi crypt32 secur32 strmiids oleaut32)
    set(PJSIP_FLAGS "")
else()
    # Linux y Windows con MSYS2/MinGW: PJSIP instalado con make install (estático) y pkg-config
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(PJSIP REQUIRED libpjproject)
    set(PJSIP_INCLUDES ${PJSIP_STATIC_INCLUDE_DIRS})
    set(PJSIP_LIBS ${PJSIP_STATIC_LIBRARIES})
    set(PJSIP_FLAGS ${PJSIP_STATIC_CFLAGS_OTHER})
    set(PJSIP_LIBDIRS ${PJSIP_STATIC_LIBRARY_DIRS})
endif()

# ---------------------------------------------------------------- QtKeychain (clave segura)
find_package(Qt6Keychain QUIET)

add_executable(softphone-sc
    main.cpp
    sipengine.h sipengine.cpp
    mainwindow.h mainwindow.cpp
    dialogs.h dialogs.cpp
    provisioning.h provisioning.cpp
    credstore.h credstore.cpp
    statsdialog.h statsdialog.cpp
    updater.h updater.cpp
    portable.h portable.cpp
    tema.h
    recursos/recursos.qrc
)
if(WIN32)
    target_sources(softphone-sc PRIVATE recursos/softphone-sc.rc)
    set_target_properties(softphone-sc PROPERTIES WIN32_EXECUTABLE ON)
endif()

target_compile_definitions(softphone-sc PRIVATE
    SOFTPHONE_VERSION="${PROJECT_VERSION}"
    SOFTPHONE_PROV_URL="${SOFTPHONE_PROV_URL}")
target_include_directories(softphone-sc PRIVATE ${PJSIP_INCLUDES})
target_compile_options(softphone-sc PRIVATE ${PJSIP_FLAGS})
if(PJSIP_LIBDIRS)
    target_link_directories(softphone-sc PRIVATE ${PJSIP_LIBDIRS})
endif()
target_link_libraries(softphone-sc PRIVATE Qt6::Widgets Qt6::Network ${PJSIP_LIBS})

if(Qt6Keychain_FOUND)
    target_compile_definitions(softphone-sc PRIVATE HAVE_QTKEYCHAIN)
    target_link_libraries(softphone-sc PRIVATE Qt6Keychain::Qt6Keychain)
    message(STATUS "QtKeychain encontrado: la clave se guarda en el llavero del sistema")
else()
    message(WARNING "Sin QtKeychain: la clave se guarda en el archivo de configuración")
endif()

# ---------------------------------------------------------------- Instalación y paquetes
include(GNUInstallDirs)
if(WIN32)
    install(TARGETS softphone-sc RUNTIME DESTINATION .)
else()
    install(TARGETS softphone-sc RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES recursos/softphone-sc.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES recursos/app.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
            RENAME softphone-sc.png)
endif()

install(FILES recursos/Guia-rapida.txt DESTINATION ${CMAKE_INSTALL_DOCDIR})

set(CPACK_PACKAGE_NAME "Softphone Santa Cruz")
set(CPACK_PACKAGE_VENDOR "Gobierno de Santa Cruz - Subsecretaría de Informática")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Softphone SIP del Gobierno de Santa Cruz")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_CONTACT "Subsecretaría de Informática")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/recursos/LICENCIA.txt")
# Windows: el instalador lo arma Inno Setup (empaquetado/softphone-sc.iss)
set(CPACK_GENERATOR "RPM;DEB")
set(CPACK_PACKAGE_FILE_NAME "SoftphoneSC-Linux")
set(CPACK_RPM_PACKAGE_NAME "softphone-sc")
set(CPACK_RPM_PACKAGE_LICENSE "GPL-2.0-or-later")
set(CPACK_RPM_PACKAGE_AUTOREQ ON)
set(CPACK_DEBIAN_PACKAGE_NAME "softphone-sc")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
include(CPack)
