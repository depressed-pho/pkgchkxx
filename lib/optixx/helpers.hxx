#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <ostream>
#include <sstream>
#include <type_traits>
#include <vector>

namespace optixx {
    namespace detail {
        // is_vector<T> inherits std::true_type if T is a std::vector, or
        // std::false_type otherwise.
        template <typename>
        struct is_vector: std::false_type {};

        template <typename T, typename Allocator>
        struct is_vector<std::vector<T, Allocator>>: std::true_type {};

        // is_vector_v<T> is true if T is a std::vector, or false
        // otherwise.
        template <typename T>
        constexpr bool is_vector_v = is_vector<T>::value;

        // validator<T> holds a predicate taking T const&, which is a
        // constant predicate returning true by default.
        template <typename T>
        struct validator {
            validator()
                : _validate([](T const&) { return true; }) {}

            template <typename Fun>
            validator&
            operator= (Fun&& fun) {
                _validate = std::forward<Fun>(fun);
                return *this;
            }

            bool
            operator() (T const& value) const {
                return _validate(value);
            }

        private:
            std::function<bool (T const&)> _validate;
        };

        /** spaces(n) repeats a space character \c n times when sent to an
         * ostream or converted to a \c std::string.
         */
        struct spaces {
            spaces(std::size_t n)
                : _n{n} {}

            std::string
            str() const {
                return std::string(_n, ' ');
            }

            operator std::string () const {
                return str();
            }

            friend std::ostream&
            operator<< (std::ostream& out, spaces const& sp) {
                for (std::size_t i = 0; i < sp._n; i++) {
                    out << ' ';
                }
                return out;
            }

        private:
            std::size_t _n;
        };

        /** pad(n, x) is like std::setw() but it doesn't mutate the stream
         * state.
         */
        template <typename T>
        struct pad {
            pad(std::size_t n, T const& x)
                : _n{n}
                , _x{x} {}

            friend std::ostream&
            operator<< (std::ostream& out, pad<T> const& p);

        private:
            std::size_t _n;
            T const&    _x;
        };

        template <typename T>
        std::ostream&
        operator<< (std::ostream& out, pad<T> const& p) {
            std::ostringstream ss;
            ss << p._x;
            return out << pad(p._n, ss.str());
        }

        inline std::ostream&
        operator<< (std::ostream& out, pad<std::string> const& p) {
            out << p._x;
            if (p._x.length() < p._n) {
                out << spaces(p._n - p._x.length());
            }
            return out;
        }

        /** Split a string into words. */
        inline std::vector<std::string_view>
        words(std::string_view str) {
            static const std::string_view seps = " \t\r\n";
            std::vector<std::string_view> ret;
            auto pos = str.find_first_not_of(seps);
            while (pos != std::string_view::npos) {
                auto next_sep = str.find_first_of(seps, pos);
                if (next_sep == std::string_view::npos) {
                    ret.push_back(str.substr(pos));
                    break;
                }
                else {
                    ret.push_back(str.substr(pos, next_sep - pos));
                    pos = str.find_first_not_of(seps, next_sep + 1);
                }
            }
            return ret;
        }
    }
}
