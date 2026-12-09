PROG = color_relay
SRCS = main.cpp app.cpp pipeline.cpp color_match.cpp digital_output.cpp log_results.cpp
OBJS = $(SRCS:.cpp=.o)
PKGS = vdostream axparameter gio-2.0 glib-2.0 libcurl jansson

# C++20, and every warning is an error.
CXXFLAGS += -std=c++20 -Wall -Wextra -Werror \
	$(shell pkg-config --cflags opencv4) \
	$(shell pkg-config --cflags $(PKGS))
LDLIBS += $(shell pkg-config --static --libs opencv4) \
	$(shell pkg-config --libs $(PKGS))

all: $(PROG)

$(PROG): $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(OBJS): *.h

clean:
	rm -f $(PROG) $(OBJS) *.eap *LICENSE.txt
