# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# SDL3 for the Windows builds of the client and the two Studios: the official MinGW developer release, digest as
# published on GitHub. "make deps" downloads it into the program's deps/, checks it and unpacks only what is needed.
# Included at the top of their Makefiles, before what uses these names.
.DEFAULT_GOAL := all

SDL_VER    = 3.4.2
SDL_SHA256 = 7b8f0c5453ea68e7afc6bacb79c44b8492aa312fce712fb3be5a7b3ada393cb2
# its source, for the Linux packages (old-linux/Dockerfile)
SDL_SOURCE_SHA256 = ef39a2e3f9a8a78296c40da701967dd1b0d0d6e267e483863ce70f8a03b4050c
SDL_TGZ    = deps/SDL3-devel-$(SDL_VER)-mingw.tar.gz
SDL_URL    = https://github.com/libsdl-org/SDL/releases/download/release-$(SDL_VER)/SDL3-devel-$(SDL_VER)-mingw.tar.gz
SDL_ROOT   = deps/SDL3-$(SDL_VER)
SDL_DIR    = $(SDL_ROOT)/x86_64-w64-mingw32
SDL_STAMP  = $(SDL_ROOT)/.extracted

deps: $(SDL_STAMP)

$(SDL_TGZ):
	@mkdir -p $(dir $@)
	curl -fL -o $@.part $(SDL_URL)
	echo "$(SDL_SHA256)  $@.part" | sha256sum -c -
	mv $@.part $@

$(SDL_STAMP): $(SDL_TGZ)
	tar -xzf $< -C deps SDL3-$(SDL_VER)/x86_64-w64-mingw32/include \
	    SDL3-$(SDL_VER)/x86_64-w64-mingw32/lib/libSDL3.dll.a \
	    SDL3-$(SDL_VER)/x86_64-w64-mingw32/bin/SDL3.dll SDL3-$(SDL_VER)/LICENSE.txt
	touch $@
