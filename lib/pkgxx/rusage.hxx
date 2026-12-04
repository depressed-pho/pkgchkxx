#pragma once

#include <pkgxx/config.h>
#include <chrono>
#if defined(HAVE_SYS_RESOURCE_H)
#  include <sys/resource.h>
#endif
#include <ostream>
#include <system_error>

namespace pkgxx {
    struct rusage {
        enum class who {
            all,
#if defined(HAVE_DECL_RUSAGE_SELF)
            self,
#endif
#if defined(HAVE_DECL_RUSAGE_CHILDREN)
            children,
#endif
        };

        rusage(who w = who::all);

        class diff {
            friend struct rusage;

            diff(std::chrono::microseconds const& utime,
                 std::chrono::microseconds const& stime,
                 std::chrono::high_resolution_clock::duration const& rtime)
                : _utime{utime}
                , _stime{stime}
                , _rtime{rtime} {}

            friend std::ostream&
            operator<< (std::ostream& out, diff const& d);

            friend rusage::diff
            operator- (rusage const& a, rusage const& b);

            std::chrono::microseconds _utime;
            std::chrono::microseconds _stime;
            std::chrono::high_resolution_clock::duration _rtime;
        };

        friend rusage::diff
        operator- (rusage const& a, rusage const& b);

    private:
        std::chrono::microseconds _utime;
        std::chrono::microseconds _stime;
        std::chrono::high_resolution_clock::time_point _rtime;
    };

    // Implementation

    rusage::rusage(who w)
        : _utime{}
        , _stime{}
        , _rtime{std::chrono::high_resolution_clock::now()} {

#if defined(HAVE_STRUCT_RUSAGE) && defined(HAVE_GETRUSAGE)
        auto const add_rusage = [&](int const w_) {
            ::rusage ru;
            if (getrusage(w_, &ru) == -1) {
                throw std::system_error(errno, std::generic_category(), "getrusage");
            }
            namespace ch = std::chrono;
            _utime += ch::seconds     (ru.ru_utime.tv_sec );
            _utime += ch::microseconds(ru.ru_utime.tv_usec);
            _stime += ch::seconds     (ru.ru_stime.tv_sec );
            _stime += ch::microseconds(ru.ru_stime.tv_usec);
        };
        switch (w) {
        case who::all:
#if defined(HAVE_DECL_RUSAGE_SELF)
            add_rusage(RUSAGE_SELF);
#endif
#if defined(HAVE_DECL_RUSAGE_CHILDREN)
            add_rusage(RUSAGE_CHILDREN);
#endif
            break;
#if defined(HAVE_DECL_RUSAGE_SELF)
        case who::self:
            add_rusage(RUSAGE_SELF);
            break;
#endif
#if defined(HAVE_DECL_RUSAGE_CHILDREN)
        case who::children:
            add_rusage(RUSAGE_CHILDREN);
            break;
#endif
        default:
            std::abort(); // Unreachable
        }
#endif
    }

    std::ostream&
    operator<< (std::ostream& out, rusage::diff const& ru) {
        auto const print_duration = [&](auto const& dur) {
            namespace ch = std::chrono;
            auto const delta = ch::duration_cast<ch::duration<double>>(dur);
            if (auto const h = ch::duration_cast<ch::duration<double, std::ratio<3600>>>(delta); h.count() > 1) {
                out << h.count() << "h";
            }
            else if (auto const m = ch::duration_cast<ch::duration<double, std::ratio<60>>>(delta); m.count() > 1) {
                out << m.count() << "m";
            }
            else if (auto const s = ch::duration_cast<ch::duration<double>>(delta); s.count() > 1) {
                out << s.count() << "s";
            }
            else if (auto const ms = ch::duration_cast<ch::duration<double, std::milli>>(delta); ms.count() > 1) {
                out << ms.count() << "ms";
            }
            else {
                auto const us = ch::duration_cast<ch::duration<double, std::micro>>(delta);
                out << us.count() << "us";
            }
        };
        print_duration(ru._utime);
        out << " user, ";
        print_duration(ru._stime);
        out << " system, ";
        print_duration(ru._utime + ru._stime);
        out << " total cpu, ";
        print_duration(ru._rtime);
        out << " wallclock";
        return out;
    }

    rusage::diff
    operator- (rusage const& a, rusage const& b) {
        return rusage::diff {
            a._utime - b._utime,
            a._stime - b._stime,
            a._rtime - b._rtime
        };
    }
}
