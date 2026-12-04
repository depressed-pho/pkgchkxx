#pragma once

#include <functional>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <vector>

namespace pkgxx {
    namespace detail {
        template <typename>
        struct is_optional: std::false_type {};

        template <typename T>
        struct is_optional<std::optional<T>>: std::true_type {};

        template <typename T>
        constexpr bool is_optional_v = is_optional<T>::value;

        template <typename>
        struct is_sequence: std::false_type {};

        template <typename T, typename Allocator>
        struct is_sequence<std::vector<T, Allocator>>: std::true_type {};

        template <typename T>
        constexpr bool is_sequence_v = is_sequence<T>::value;
    }

    /** An implementation of TAP producer -- Test Anything Protocol.
     */
    struct tap {
        using name_t   = std::optional<std::string_view>;
        using reason_t = std::optional<std::string_view>;

        tap()
            : _num_passed(0)
            , _num_failed(0) {}

        /** Invoke a function with an exception guard. When an exception is
         * thrown from the function, it emits a "Bail out!" directive. The
         * returned value is a preferred status code for exitting.
         */
        int
        run(std::function<void (tap&)> const& fn);

        // FIXME: We seriously want to use std::source_location here but
        // it's a C++20 thing.
        void
        pass(name_t const& name = std::nullopt);

        void
        fail(name_t const& name = std::nullopt);

        void
        diag(std::string_view const& msg);

        template <typename T0, typename T1>
        void
        is(T0 const& got, T1 const& expected, name_t const& name = std::nullopt);

        template <typename T0, typename T1>
        void
        is_deeply(T0 const& got, T1 const& expected, name_t const& name = std::nullopt);

        template <typename T0, typename T1>
        void
        lt(T0 const& got, T1 const& expected, name_t const& name = std::nullopt);

        [[noreturn]] void
        BAIL_OUT(reason_t const& reason = std::nullopt);

    private:
        unsigned _num_passed;
        unsigned _num_failed;
    };

    // Implementation

    namespace detail {
        inline constexpr int const MAX_SHOW_LENGTH = 256;

        template <typename T>
        std::string
        show(const T& val) {
            std::ostringstream ss;
            ss << val;
            auto const str = ss.str();

            if (str.length() <= MAX_SHOW_LENGTH) {
                return str;
            }
            else {
                std::ostringstream ss;
                ss << str.length() << " bytes of string";
                return ss.str();
            }
        }
    }

    template <typename T0, typename T1>
    void
    tap::is(T0 const& got, T1 const& expected, name_t const& name) {
        if (got == expected) {
            pass(name);
        }
        else {
            fail(name);

            std::ostringstream ss;
            ss << "Expected " << detail::show(expected)
               << " but got " << detail::show(got);
            diag(ss.str());
        }
    }

    template <typename T0, typename T1>
    void
    tap::is_deeply(T0 const& got, T1 const& expected, name_t const& name) {
        if constexpr (detail::is_optional_v<T0>) {
            static_assert(detail::is_optional_v<T1>);
            if (got.has_value()) {
                if (expected.has_value()) {
                    is(*got, *expected, name);
                }
                else {
                    fail(name);

                    std::ostringstream ss;
                    ss << "Expected std::nullopt but got " << detail::show(*got);
                    diag(ss.str());
                }
            }
            else {
                if (expected.has_value()) {
                    fail(name);

                    std::ostringstream ss;
                    ss << "Expected " << detail::show(*expected) << " but got std::nullopt";
                    diag(ss.str());
                }
                else {
                    pass(name);
                }
            }
        }
        else if constexpr (detail::is_sequence_v<T0>) {
            static_assert(detail::is_sequence_v<T1>);
            for (typename T0::size_type i = 0; i < got.size(); i++) {
                if (i >= expected.size()) {
                    fail(name);

                    std::ostringstream ss;
                    ss << "Excess item found at index " << i
                       << ": " << detail::show(got.at(i));
                    diag(ss.str());
                    return;
                }
                else if (got.at(i) != expected.at(i)) {
                    fail(name);

                    std::ostringstream ss;
                    ss << "Difference found at index " << i
                       << ": expected " << detail::show(expected.at(i))
                       << " but got " << detail::show(got.at(i));
                    diag(ss.str());
                    return;
                }
            }
            if (got.size() < expected.size()) {
                fail(name);

                auto const i = got.size();
                std::ostringstream ss;
                ss << "Missing item at index " << i
                   << ": expected " << detail::show(expected.at(i));
                diag(ss.str());
            }
            else {
                pass(name);
            }
        }
        else {
            throw std::invalid_argument{"Unsupported container type"};
        }
    }

    template <typename T0, typename T1>
    void
    tap::lt(T0 const& got, T1 const& expected, name_t const& name) {
        if (got < expected) {
            pass(name);
        }
        else {
            fail(name);

            std::ostringstream ss;
            ss << "Expected "         << detail::show(expected)
               << " to be less than " << detail::show(got);
            diag(ss.str());
        }
    }
}
