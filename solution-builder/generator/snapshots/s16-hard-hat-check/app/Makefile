PROG = hardhat_check
SRCS = main.cpp app.cpp pipeline.cpp custom_detector.cpp count_and_hold.cpp camera_events.cpp log_results.cpp
OBJS = $(SRCS:.cpp=.o)
PKGS = vdostream liblarod axparameter axevent gio-2.0 glib-2.0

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
