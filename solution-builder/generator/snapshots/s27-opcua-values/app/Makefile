PROG = opcua_values
SRCS = main.cpp app.cpp node_watcher.cpp threshold.cpp overlay_text.cpp camera_events.cpp
OBJS = $(SRCS:.cpp=.o)
PKGS = vdostream axparameter axevent axoverlay2 cairo gio-2.0 glib-2.0

# C++20, and every warning is an error.
CXXFLAGS += -std=c++20 -Wall -Wextra -Werror \
	$(shell pkg-config --cflags open62541) -Wno-error=maybe-uninitialized \
	$(shell pkg-config --cflags $(PKGS))
LDLIBS += $(shell pkg-config --static --libs open62541) \
	$(shell pkg-config --libs $(PKGS))

all: $(PROG)

$(PROG): $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(OBJS): *.h

clean:
	rm -f $(PROG) $(OBJS) *.eap *LICENSE.txt
