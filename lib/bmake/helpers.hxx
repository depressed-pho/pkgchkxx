#pragma once

#include <type_traits>
#include <utility>

namespace bmake {
    namespace detail {
        template <class T, class Tag>
        struct newtype_class: T {
        private:
            using self = newtype_class<T, Tag>;

        public:
            using T::T;

            newtype_class()            = default;
            newtype_class(self const&) = default;
            newtype_class(self&&)      = default;
            newtype_class(T const& v)
                : T{v} {}
            newtype_class(T&& v)
                : T{std::move(v)} {}

            self& operator= (self const&) = default;
            self& operator= (self&&)      = default;

            T&       inner()       noexcept { return *this; }
            T const& inner() const noexcept { return *this; }
        };

        template <typename T, class Tag>
        struct newtype_non_class {
        private:
            using self = newtype_non_class<T, Tag>;

        public:
            newtype_non_class()            = default;
            newtype_non_class(self const&) = default;
            newtype_non_class(self&&)      = default;
            newtype_non_class(T const& v)
                : _v{v} {}
            newtype_non_class(T&& v)
                : _v{std::move(v)} {}

            self& operator= (self const&) = default;
            self& operator= (self&&)      = default;

            T&       inner()       noexcept { return _v; }
            T const& inner() const noexcept { return _v; }

        private:
            T _v;
        };
    }

    /** \c newtype<T, Tag> is a strong-typedef of type \c T. */
    template <typename T, class Tag>
    using newtype =
        std::conditional_t<
            std::is_class_v<T>,
            detail::newtype_class<T, Tag>,
            detail::newtype_non_class<T, Tag>
            >;

    /** construct<T>{} is a functional object that, when called, constructs
     * \c T with given argument. But why is this not in the standard
     * library? Or am I blind?
     */
    template <typename T>
    struct construct {
        template <typename... Args>
        T
        operator() (Args&&... args) {
            return T{std::forward<Args>(args)...};
        }
    };
}
