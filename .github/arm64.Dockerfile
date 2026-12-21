FROM public.ecr.aws/docker/library/ubuntu:focal

SHELL ["/bin/bash", "-eo", "pipefail", "-c"]
ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update; \
    apt-get install -y --no-install-recommends \
        ca-certificates curl wget gnupg software-properties-common lsb-release \
        git ccache ninja-build pkg-config python3 libstdc++-10-dev \
        libgl-dev libopengl-dev libgles-dev libxext-dev \
        libpng-dev libboost-dev libogg-dev libvorbis-dev zlib1g-dev libcurl4-openssl-dev

RUN curl -fsSL --retry 5 https://apt.llvm.org/llvm.sh -o /tmp/llvm.sh; \
    bash /tmp/llvm.sh 18; \
    rm /tmp/llvm.sh

RUN curl -fsSL https://github.com/Kitware/CMake/releases/download/v3.31.3/cmake-3.31.3-linux-$(uname -m).tar.gz | \
    tar -xz --strip-components=1 -C /usr/local

ENV CC=clang-18 CXX=clang++-18 CMAKE_GENERATOR=Ninja CMAKE_BUILD_TYPE=Release

RUN build() { \
        git init -q "/tmp/$1"; \
        git -C "/tmp/$1" fetch -q --depth 1 "https://github.com/$1.git" "$2"; \
        git -C "/tmp/$1" checkout -q FETCH_HEAD; \
        cmake -S "/tmp/$1" -B "/tmp/$1/build" -DBUILD_TESTING=OFF "${@:3}"; \
        cmake --build "/tmp/$1/build"; \
        cmake --install "/tmp/$1/build"; \
        rm -rf "/tmp/$1"; \
    }; \
    build libsdl-org/SDL release-2.32.0 -DSDL_TEST=OFF; \
    build libsdl-org/SDL_net release-2.2.0 -DBUILD_SHARED_LIBS=ON; \
    build nih-at/libzip 0581df510597b46c28509e9d4b5998cf5fecb636 \
        -DBUILD_TOOLS=OFF -DBUILD_REGRESS=OFF -DBUILD_EXAMPLES=OFF -DBUILD_DOC=OFF \
        -DENABLE_OPENSSL=OFF -DENABLE_GNUTLS=OFF -DENABLE_MBEDTLS=OFF; \
    build nlohmann/json f3dc4684b40a124cabc8554967c2cd8db54f15dd -DJSON_BuildTests=OFF; \
    build leethomason/tinyxml2 57ec94127bda7979282315b7d4b0059eeb6f3b5d -DBUILD_SHARED_LIBS=ON; \
    build gabime/spdlog 3335c380a08c5e0f5117a66622df6afdb3d74959 -DSPDLOG_BUILD_EXAMPLE=OFF; \
    ldconfig

ENV CMAKE_C_COMPILER_LAUNCHER=ccache CMAKE_CXX_COMPILER_LAUNCHER=ccache
