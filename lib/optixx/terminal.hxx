#pragma once

// This is why optixx cannot be free from a separate configure phase.
#include <pkgxx/config.h>

#if defined(HAVE_FCNTL_H)
#  include <fcntl.h>
#endif
#if defined(HAVE_SYS_IOCTL_H)
#  include <sys/ioctl.h>
#endif

namespace optixx {
    template <typename T>
    struct dimension {
        T width;
        T height;
    };

    inline dimension<std::size_t>
    term_size() {
#if defined(HAVE_IOCTL) && defined(TIOCGWINSZ) && defined(HAVE_STRUCT_WINSIZE)
        if (int const fd = open("/dev/tty", O_RDONLY|O_NOCTTY); fd >= 0) {
            // <sys/ioctl.h> is supposed to define this struct.
            struct winsize ws;
            if (ioctl(fd, TIOCGWINSZ, &ws) == 0) {
                return dimension<std::size_t>{ws.ws_col, ws.ws_row};
            }
        }
#endif
        // This is only a guess, a bad one.
        return dimension<std::size_t>{80, 24};
    }
}
