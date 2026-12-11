PROG = plc_relay
SRCS = main.cpp app.cpp plc_reader.cpp threshold.cpp digital_output.cpp overlay_text.cpp
OBJS = $(SRCS:.cpp=.o)
PKGS = vdostream axparameter axoverlay2 cairo gio-2.0 glib-2.0 libcurl jansson

# C++20, and every warning is an error.
CXXFLAGS += -std=c++20 -Wall -Wextra -Werror \
	$(shell pkg-config --cflags $(PKGS))
LDLIBS += $(shell pkg-config --libs $(PKGS))

all: $(PROG)

$(PROG): $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(OBJS): *.h

clean:
	rm -f $(PROG) $(OBJS) *.eap *LICENSE.txt
