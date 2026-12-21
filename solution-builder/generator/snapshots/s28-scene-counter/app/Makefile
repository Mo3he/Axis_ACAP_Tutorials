PROG = scene_counter
SRCS = main.cpp app.cpp scene_objects.cpp count_and_hold.cpp overlay_boxes.cpp camera_events.cpp
OBJS = $(SRCS:.cpp=.o)
PKGS = device-data-hub-client-c axparameter axevent bbox gio-2.0 glib-2.0 jansson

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
