// Axoverlay 2, shared by every component that draws overlays.
//
// axo_start() connects the whole program to the overlay service, and
// axo_stop() removes *every* overlay the program made. So when two
// components draw, say a clock and a panel, neither may stop Axoverlay
// while the other still draws. Each holds an OverlayService instead: the
// first one starts Axoverlay, the last one to go stops it. Main thread only.
#pragma once

#include <axoverlay2.h>
#include <stdexcept>
#include <string>

class OverlayService {
public:
    OverlayService() {
        if (users() == 0) {
            axo_err* error = nullptr;
            if (!axo_start(nullptr, &error)) {
                std::string message = axo_err_get_message(error);
                axo_err_clear(&error);
                throw std::runtime_error("Could not start Axoverlay 2: " + message);
            }
        }
        users()++;
    }
    ~OverlayService() {
        if (--users() == 0) {
            axo_stop(nullptr);
        }
    }
    OverlayService(const OverlayService&)            = delete;
    OverlayService& operator=(const OverlayService&) = delete;

private:
    // One count for the whole program, however many files include this.
    static int& users() {
        static int count = 0;
        return count;
    }
};
