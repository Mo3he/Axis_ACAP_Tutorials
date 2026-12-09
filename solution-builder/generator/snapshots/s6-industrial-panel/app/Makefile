PROG = panel_watch
SRCS = main.cpp app.cpp pipeline.cpp gauge_reader.cpp color_match.cpp area_change.cpp camera_events.cpp mqtt_publish.cpp home_assistant.cpp
OBJS = $(SRCS:.cpp=.o)
PKGS = vdostream axparameter axevent gio-2.0 glib-2.0

# C++20, and every warning is an error.
CXXFLAGS += -std=c++20 -Wall -Wextra -Werror \
	$(shell pkg-config --cflags opencv4) \
	-I/opt/paho/include \
	$(shell pkg-config --cflags $(PKGS))
LDLIBS += $(shell pkg-config --static --libs opencv4) \
	/opt/paho/lib/libpaho-mqtt3a.a -lpthread \
	$(shell pkg-config --libs $(PKGS))

all: $(PROG)

$(PROG): $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(OBJS): *.h

clean:
	rm -f $(PROG) $(OBJS) *.eap *LICENSE.txt
