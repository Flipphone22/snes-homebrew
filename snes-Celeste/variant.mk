# Included by every console's Makefile. make builds Celeste Classic; make OLD_SITE=1
# builds the mod Celeste Old Site, from its own data and in a folder of its own.
ifeq ($(OLD_SITE),1)
VARIANT := -oldsite
ASSETS := src/assets/oldsite
VARIANT_FLAGS := -DOLD_SITE=1
VARIANT_ASM_FLAGS := -Wa,-defsym,OLD_SITE=1
VARIANT_HEADERS := $(wildcard src/oldsite/*.h)
else
VARIANT :=
ASSETS := src/assets
VARIANT_FLAGS :=
VARIANT_ASM_FLAGS :=
VARIANT_HEADERS :=
endif
