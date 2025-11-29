# Include the core environment definitions; this will set $(TOP).
include ../../py/mkenv.mk
-include mpconfigport.mk
# Include py core make definitions.
include $(TOP)/py/py.mk
include $(TOP)/extmod/extmod.mk

CC = arm-mingw32ce-gcc
# Set CFLAGS and libraries.
CFLAGS += -I. -I$(BUILD) -I$(TOP) -D_WIN32_WCE=0x502 
LIBS += -lm -lws2 

# Define the required source files.
SRC_C = \
    main.c \
    mphalport.c \
    shared/readline/readline.c \
    shared/runtime/gchelper_generic.c \
    shared/runtime/pyexec.c \
    shared/runtime/stdout_helpers.c \
	shared/runtime/interrupt_char.c \
	shared/netutils/netutils.c	\
	extmod/vfs.c \
	extmod/modvfs.c \
	extmod/modhashlib.c \
	extmod/moddeflate.c \
	extmod/moductypes.c \
	mbedtls/mbedtls_port.c \
	extmod/modwebsocket.c \
	extmod/modos.c \
	extmod/os_dupterm.c \
	extmod/modwebrepl.c \
	extmod/modjson.c \
	extmod/modre.c \
	extmod/modheapq.c \
	extmod/modbinascii.c \
	extmod/modtime.c \
	extmod/modtls_mbedtls.c \
	modsocket.c \
	mpthreadport.c \
	modgdi.c \
	vfs_wince.c	 \
	modwincevfs.c \
	vfs_wince_file.c \
    extmod/vfs_reader.c	\
	$(BUILD)/frozen_content.c \
	$(SRC_THIRDPARTY_C)

    


# Define source files containung qstrs.
SRC_QSTR += shared/readline/readline.c shared/runtime/pyexec.c vfs_wince.c vfs_wince_file.c modwincevfs.c modsocket.c modgdi.c

FROZEN_MANIFEST = frozen_manifest.py
# Define the required object files.
OBJ += $(PY_CORE_O)
OBJ += $(addprefix $(BUILD)/, $(SRC_C:.c=.o))
OBJ += $(addprefix $(BUILD)/, $(SRC_CXX:.cpp=.o))

# Define the top-level target, the main firmware.
all: $(BUILD)/mpy.exe

# Define how to build the firmware.
$(BUILD)/mpy.exe: $(OBJ)
	$(ECHO) "LINK $@"
	$(Q)$(CC) $(LDFLAGS) -o $@ $^ $(LIBS)


# Include remaining core make rules.
include $(TOP)/py/mkrules.mk