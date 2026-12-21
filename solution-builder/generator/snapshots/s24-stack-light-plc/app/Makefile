PROG = light_plc
SRCS = main.cpp app.cpp pipeline.cpp stack_light.cpp modbus_server.cpp opcua_server.cpp log_results.cpp
OBJS = $(SRCS:.cpp=.o)
PKGS = vdostream axparameter gio-2.0 glib-2.0

# C++20, and every warning is an error.
CXXFLAGS += -std=c++20 -Wall -Wextra -Werror \
	$(shell pkg-config --cflags opencv4) \
	$(shell pkg-config --cflags open62541) -Wno-error=maybe-uninitialized \
	$(shell pkg-config --cflags $(PKGS))
LDLIBS += $(shell pkg-config --static --libs opencv4) \
	$(shell pkg-config --static --libs open62541) \
	$(shell pkg-config --libs $(PKGS))

all: $(PROG)

$(PROG): $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(OBJS): *.h

clean:
	rm -f $(PROG) $(OBJS) *.eap *LICENSE.txt
