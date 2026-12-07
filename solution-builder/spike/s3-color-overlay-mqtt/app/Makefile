PROG = sol_color_overlay_mqtt
SRCS = main.cpp app.cpp pipeline.cpp color_match.cpp overlay_text.cpp mqtt_publish.cpp
OBJS = $(SRCS:.cpp=.o)
PKGS = vdostream axparameter axoverlay2 cairo gio-2.0 glib-2.0

# C++20, every warning an error. OpenCV is static (--static lists what it
# needs); Paho's asynchronous client was built in the Dockerfile.
CXXFLAGS += -std=c++20 -Wall -Wextra -Werror -I/opt/paho/include \
	$(shell pkg-config --cflags opencv4 $(PKGS))
LDLIBS += /opt/paho/lib/libpaho-mqtt3a.a -lpthread \
	$(shell pkg-config --static --libs opencv4) $(shell pkg-config --libs $(PKGS))

all: $(PROG)

$(PROG): $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(OBJS): *.h

clean:
	rm -f $(PROG) $(OBJS) *.eap *LICENSE.txt
