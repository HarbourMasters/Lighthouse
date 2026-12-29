include(FetchContent)

# =================================== SDL2 ===================================
find_package(SDL2 QUIET)
if(NOT SDL2_FOUND)
    FetchContent_Declare(
        SDL2
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG release-2.32.10
        GIT_SHALLOW TRUE
        OVERRIDE_FIND_PACKAGE
    )
    FetchContent_MakeAvailable(SDL2)
endif()

# ================================= SDL2_net =================================
find_package(SDL2_net QUIET)
if(USE_NETWORKING AND NOT SDL2_net_FOUND)
    set(SDL2NET_SAMPLES OFF)
    set(SDL2NET_INSTALL OFF)
    set(_lh_saved_build_shared_libs ${BUILD_SHARED_LIBS})
    set(BUILD_SHARED_LIBS ON)
    FetchContent_Declare(
        SDL2_net
        GIT_REPOSITORY https://github.com/libsdl-org/SDL_net.git
        GIT_TAG release-2.2.0
        GIT_SHALLOW TRUE
        OVERRIDE_FIND_PACKAGE
    )
    FetchContent_MakeAvailable(SDL2_net)
    set(BUILD_SHARED_LIBS ${_lh_saved_build_shared_libs})

    file(MAKE_DIRECTORY "${sdl2_net_BINARY_DIR}/include/SDL2")
    file(COPY "${sdl2_net_SOURCE_DIR}/SDL_net.h" DESTINATION "${sdl2_net_BINARY_DIR}/include/SDL2")
    target_include_directories(SDL2_net INTERFACE "${sdl2_net_BINARY_DIR}/include")
endif()

# ============================== Ogg and Vorbis ==============================
find_package(Ogg QUIET)
if(NOT Ogg_FOUND)
    FetchContent_Declare(
        Ogg
        GIT_REPOSITORY https://github.com/xiph/ogg.git
        GIT_TAG v1.3.5
        GIT_SHALLOW TRUE
        OVERRIDE_FIND_PACKAGE
    )
    FetchContent_MakeAvailable(Ogg)
endif()

find_package(Vorbis QUIET)
if(NOT Vorbis_FOUND)
    FetchContent_Declare(
        Vorbis
        GIT_REPOSITORY https://github.com/xiph/vorbis.git
        GIT_TAG v1.3.7
        GIT_SHALLOW TRUE
        OVERRIDE_FIND_PACKAGE
    )
    FetchContent_MakeAvailable(Vorbis)

    foreach(component vorbis vorbisenc vorbisfile)
        if(TARGET ${component} AND NOT TARGET Vorbis::${component})
            add_library(Vorbis::${component} ALIAS ${component})
        endif()
    endforeach()
endif()
