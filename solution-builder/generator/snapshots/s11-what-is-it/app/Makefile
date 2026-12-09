PROG = what_is_it
SRCS = main.cpp app.cpp pipeline.cpp classifier.cpp mqtt_publish.cpp home_assistant.cpp
OBJS = $(SRCS:.cpp=.o)
PKGS = vdostream liblarod axparameter gio-2.0 glib-2.0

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
