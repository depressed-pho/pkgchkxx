#pragma once

#include <unistd.h>

namespace pkgxx {
    pid_t
    cgetpid() {
        return getpid();
    }
}
