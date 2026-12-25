# Circle bare-metal Raspberry Pi 4 firmware target.
include ../../circle-stdlib/Config.mk

CIRCLEHOME = ../../circle-stdlib/libs/circle
NEWLIBDIR = ../../circle-stdlib/install/$(NEWLIB_ARCH)

OBJS = main.o kernel.o \
    ../../src/engine/audio_output.o \
    ../../src/engine/config.o \
    ../../src/engine/cz1_tone.o \
    ../../src/engine/cz1_sysex.o \
    ../../src/engine/cz1_pd.o \
    ../../src/engine/cz1_envelope.o \
    ../../src/engine/cz1_vibrato.o \
    ../../src/engine/cz1_key_follow.o \
    ../../src/engine/midi_parser.o \
    ../../src/engine/pd_oscillator.o \
    ../../src/engine/envelope.o \
    ../../src/engine/voice.o \
    ../../src/engine/synth.o \
    ../../src/engine/tone_bank.o \
    ../../src/engine/operation_memory.o

STANDARD = -std=c++17 -Wno-aligned-new
DIN_UART_DEVICE ?= 0
CFLAGS += -DMINICZ1_DIN_UART_DEVICE=$(DIN_UART_DEVICE)
include $(CIRCLEHOME)/Rules.mk

CFLAGS += -I"$(NEWLIBDIR)/include" -I$(STDDEF_INCPATH) \
    -I../../circle-stdlib/include -I../../circle-stdlib/libs/circle/addon \
    -I../../include

LIBS := "$(NEWLIBDIR)/lib/libm.a" "$(NEWLIBDIR)/lib/libc.a" \
    "$(NEWLIBDIR)/lib/libcirclenewlib.a" \
    $(CIRCLEHOME)/addon/display/libdisplay.a \
    $(CIRCLEHOME)/addon/SDCard/libsdcard.a \
    $(CIRCLEHOME)/lib/usb/libusb.a \
    $(CIRCLEHOME)/lib/input/libinput.a \
    $(CIRCLEHOME)/lib/sound/libsound.a \
    $(CIRCLEHOME)/addon/fatfs/libfatfs.a \
    $(CIRCLEHOME)/lib/fs/libfs.a \
    $(CIRCLEHOME)/lib/sched/libsched.a \
    $(CIRCLEHOME)/lib/libcircle.a

-include $(DEPS)
