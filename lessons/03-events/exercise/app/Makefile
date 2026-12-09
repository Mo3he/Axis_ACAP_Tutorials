PROG = tut_events
SRCS = main.c
# TODO 1: Add axevent to the libraries the app uses.
PKGS = axparameter glib-2.0

# No -Werror here, so it builds while TODOs are still open.
CFLAGS += -Wall -Wextra $(shell pkg-config --cflags $(PKGS))
LDLIBS += $(shell pkg-config --libs $(PKGS))

all: $(PROG)

$(PROG): $(SRCS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

clean:
	rm -f $(PROG) *.eap *LICENSE.txt
