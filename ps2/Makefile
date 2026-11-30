EE_BIN = build/funkin-ps2.elf
EE_OBJS = src/main.o src/rhythm.o src/chart.o src/controller.o src/video.o src/audio.o src/game.o src/filesystem.o \
	src/audsrv_irx.o src/iomanX_irx.o src/fileXio_irx.o src/usbd_irx.o src/usbhdfsd_irx.o

EE_CFLAGS += -DNEWLIB_PORT_AWARE
EE_INCS += -I$(PS2DEV)/gsKit/include -I$(PS2SDK)/ports/include
EE_LDFLAGS += -L$(PS2DEV)/gsKit/lib -L$(PS2SDK)/ports/lib
EE_LIBS = -lfileXio -lgskit -ldmakit -lpad -laudsrv -lpatches

IRX_NAMES = audsrv iomanX fileXio usbd usbhdfsd

all: $(EE_BIN)

build/%.irx: $(PS2SDK)/iop/irx/%.irx
	@mkdir -p build
	cp $< $@

src/%_irx.o: build/%.irx
	mips64r5900el-ps2-elf-objcopy -I binary -O elf32-littlemips -B mips $< $@

clean:
	rm -f $(EE_OBJS) $(EE_BIN) build/*.irx

.PHONY: all clean

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
