# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# An older Linux to build the packages on that others download ("make dist"): a program runs only where the C library
# is at least as new as where it was built. Ubuntu 22.04 has glibc 2.35, so has every system since 2022 or a newer one.
# SDL3 is built here too. It looks for the desktop's libraries when it starts (X11, Wayland, ...) and does without those
# that are missing; the one a distribution ships can demand all of them.
FROM ubuntu:22.04

RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        g++-12 make cmake ninja-build pkg-config curl ca-certificates \
        libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev \
        libwayland-dev libxkbcommon-dev libdecor-0-dev libegl-dev libgles-dev libgl-dev libdrm-dev libgbm-dev \
        libdbus-1-dev libibus-1.0-dev \
    && rm -rf /var/lib/apt/lists/*

# the version and digest are in ../sdl.mk
ARG SDL_VER
ARG SDL_SHA256
RUN mkdir /tmp/sdl && cd /tmp/sdl \
    && curl -fsSL -o sdl.tar.gz https://github.com/libsdl-org/SDL/releases/download/release-$SDL_VER/SDL3-$SDL_VER.tar.gz \
    && echo "$SDL_SHA256  sdl.tar.gz" | sha256sum -c - \
    && tar -xzf sdl.tar.gz && cd SDL3-$SDL_VER \
    && CC=gcc-12 CXX=g++-12 cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr/local \
        -DCMAKE_INSTALL_LIBDIR=lib -DSDL_STATIC=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_AUDIO=OFF -DSDL_CAMERA=OFF \
    && cmake --build build && cmake --install build --strip \
    && cp LICENSE.txt /usr/local/share/SDL3-LICENSE.txt \
    && rm -rf /tmp/sdl && ldconfig
