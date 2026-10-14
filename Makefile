#!/usr/bin/make -f
# Hyperroom (working name). Windows VST3 + CLAP (for FL Studio), built from Linux:
#   make WINDOWS=true CC=x86_64-w64-mingw32-gcc CXX=x86_64-w64-mingw32-g++
# macOS AU + VST3 + CLAP: just `make` on a Mac
# DPF goes inside this folder; ../dpf and ../crt-scope-vst/dpf also work
DPF_PATH ?= $(firstword $(wildcard dpf ../dpf ../crt-scope-vst/dpf))
DPF_TARGET_DIR = bin
DPF_BUILD_DIR = build
NAME = Hyperroom
FILES_DSP = Plugin.cpp
FILES_UI  = UI.cpp

include $(DPF_PATH)/Makefile.plugins.mk

BUILD_CXX_FLAGS += -std=gnu++17

TARGETS += vst3 clap
ifeq ($(MACOS),true)
TARGETS += au   # GarageBand / Logic
endif
all: $(TARGETS)
