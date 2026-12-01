include $(PS2SDK)/samples/Makefile.pref

EE_BIN = build/funkin-ps2.elf
EE_OBJS = src/main.o src/rhythm.o src/chart.o src/controller.o src/video.o src/texture.o src/character.o src/stage.o src/menu.o src/audio.o src/game.o src/filesystem.o src/embedded_irx.o

EE_CFLAGS += -DNEWLIB_PORT_AWARE
EE_INCS += -I$(PS2DEV)/gsKit/include -I$(PS2SDK)/ports/include
EE_LDFLAGS += -L$(PS2DEV)/gsKit/lib -L$(PS2SDK)/ports/lib
EE_LIBS = -lfileXio -lgskit -ldmakit -lpad -laudsrv -lpatches

all: $(EE_BIN)

build/%.irx: $(PS2SDK)/iop/irx/%.irx
	@mkdir -p build
	cp $< $@

src/embedded_irx.o: src/embedded_irx.S build/audsrv.irx build/iomanX.irx build/fileXio.irx build/usbd.irx build/usbhdfsd.irx build/bdm.irx build/usbmass_bd.irx build/bdmfs_fatfs.irx
	$(EE_CC) $(EE_CFLAGS) $(EE_INCS) -c src/embedded_irx.S -o $@

clean:
	rm -f $(EE_OBJS) $(EE_BIN) build/*.irx

.PHONY: all clean

include $(PS2SDK)/samples/Makefile.eeglobal
