include ../../makefile.inc

LIB_NAME := mod-xpon-dummy

# build destination directories
OUTPUTDIR = ../../output/$(MACHINE)/$(LIB_NAME)
OBJDIR = $(OUTPUTDIR)

# TARGETS
TARGET_SO = $(OBJDIR)/$(LIB_NAME).so

# directories
# source directories
SRCDIR = .
INCDIR_PRIV = ../../include_priv
INCDIRS = $(INCDIR_PRIV)  $(if $(STAGINGDIR), $(STAGINGDIR)/include $(STAGINGDIR)/usr/include)
STAGING_LIBDIR = $(if $(STAGINGDIR), -L$(STAGINGDIR)/lib) $(if $(STAGINGDIR), -L$(STAGINGDIR)/usr/lib)

# TODO
#SOURCES = $(wildcard $(SRCDIR)/*.c)
SOURCES = main.c
OBJECTS = $(addprefix $(OBJDIR)/,$(SOURCES:.c=.o))

# compilation and linking flags
CFLAGS += -Werror -Wall -Wextra \
          -Wformat=2 -Wshadow \
          -Wwrite-strings -Wredundant-decls \
          -Wno-attributes \
          -Wno-format-nonliteral \
          -fPIC -g3 $(addprefix -I ,$(INCDIRS)) \
          -DSAHTRACES_ENABLED -DSAHTRACES_LEVEL=500 -fvisibility=hidden

# Many plugins use following flag. I put it in comment because I do not always
# provide a declaration. IMO that's not a problem.
#CFLAGS += -Wmissing-declarations

ifeq ($(CC_NAME),g++)
CFLAGS += -std=c++2a
else
CFLAGS += -Wstrict-prototypes -Wold-style-definition -Wnested-externs -std=gnu11
endif

LDFLAGS += -shared -fPIC $(STAGING_LIBDIR) \
           -lamxc -lamxm -lamxp -lsahtrace

# targets
all: $(TARGET_SO)

$(TARGET_SO): $(OBJECTS)
	$(CC) -Wl,-soname,$(COMPONENT).so -o $@ $(OBJECTS) $(LDFLAGS)

-include $(OBJECTS:.o=.d)

$(OBJDIR)/%.o: $(SRCDIR)/%.c | $(OBJDIR)/
	$(CC) $(CFLAGS) -c -o $@ $<
	@$(CC) $(CFLAGS) -MM -MP -MT '$(@) $(@:.o=.d)' -MF $(@:.o=.d) $(<)

$(OBJDIR)/:
	$(MKDIR) -p $@

clean:
	rm -rf $(OUTPUTDIR)

.PHONY: all clean
