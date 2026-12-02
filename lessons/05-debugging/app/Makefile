PROG = tut_debug
SRCS = main.c
PKGS = axparameter glib-2.0

# -g keeps debug information so gdb can show source lines (see the lesson).
CFLAGS += -g -Wall -Wextra -Werror $(shell pkg-config --cflags $(PKGS))
LDLIBS += $(shell pkg-config --libs $(PKGS))

all: $(PROG)

$(PROG): $(SRCS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

clean:
	rm -f $(PROG) *.eap *LICENSE.txt
