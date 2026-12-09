PROG = health_ha
SRCS = main.cpp app.cpp sys_readings.cpp mqtt_publish.cpp home_assistant.cpp overlay_text.cpp
OBJS = $(SRCS:.cpp=.o)
PKGS = vdostream axparameter axoverlay2 cairo gio-2.0 glib-2.0

# C++20, and every warning is an error.
CXXFLAGS += -std=c++20 -Wall -Wextra -Werror \
	-I/opt/paho/include \
	$(shell pkg-config --cflags $(PKGS))
LDLIBS += /opt/paho/lib/libpaho-mqtt3a.a -lpthread \
	$(shell pkg-config --libs $(PKGS))

all: $(PROG)

$(PROG): $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(OBJS): *.h

clean:
	rm -f $(PROG) $(OBJS) *.eap *LICENSE.txt
