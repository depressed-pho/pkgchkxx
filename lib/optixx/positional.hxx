#pragma once

#include <cstddef>
#include <optional>
#include <optixx/helpers.hxx>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace optixx {
    struct positional_base {
    protected:
        positional_base() = default;

        positional_base(std::string_view name)
            : _name{name} {

            if (name.empty()) {
                throw std::invalid_argument{"Argument names must be non-empty"};
            }
        }

        std::optional<std::string_view> const&
        name() const noexcept {
            return _name;
        }

    public:
#if !defined(DOXYGEN)
        virtual bool
        is_multi() const noexcept = 0;

        virtual void
        parse(std::size_t pos, std::string_view const& arg) = 0;

        virtual void
        done() = 0;

        virtual std::optional<std::string>
        render() const = 0;
#endif

    private:
        std::optional<std::string_view> _name;
    };

    // NOTE: When we switch to C++23 we would be using "deduced this"
    // instead of this CRTP hack.
    template <typename Derived, typename ValueT>
    struct single_positional: public positional_base {
    protected:
        single_positional()
            : positional_base{}
            , _done{[](auto const&) {}} {}

        single_positional(std::string_view name)
            : positional_base{name}
            , _done{[](auto const&) {}} {}

        template <typename Fun>
        void
        set_validator(Fun&& fun) {
            _validate = std::forward<Fun>(fun);
            if (_default_val) {
                if (!_validate(*_default_val)) {
                    throw std::invalid_argument{
                        "Validator returned false for the given default value"};
                }
            }
        }

    public:
        /** Set a default value for the positional argument, which will be
         * used if it doesn't occur in the program arguments.
         */
        Derived&&
        default_val(ValueT const& value) && {
            if (!_validate(value)) {
                throw std::invalid_argument{
                    "Validator returned false for the given default value"};
            }
            _default_val.emplace(value);
            return static_cast<Derived&&>(*this);
        }

        /** Set an additional validator function to check if a parsed value
         * of \c ValueT is valid. The function should return true if the
         * value is valid, or false otherwise.
         */
        template <typename Fun>
        Derived&&
        validate(Fun&& fun) && {
            _validate = std::forward<Fun>(fun);
            if (_default_val) {
                if (!_validate(*_default_val)) {
                    throw std::invalid_argument{
                        "Validator returned false for the given default value"};
                }
            }
            return static_cast<Derived&&>(*this);
        }

        /** Tell the option where to store the value when it's known. The
         * expression "T& var; ValueT const& val; var = val;" must be
         * well-formed.
         */
        template <typename T>
        Derived&&
        store_to(T& variable) && {
            _done =
                [&variable](std::optional<ValueT> const& value) {
                    if (value) {
                        variable = *value;
                    }
                    else {
                        variable = ValueT{};
                    }
                };
            return static_cast<Derived&&>(*this);
        }

        /** Tell the option to invoke a callback function when the option
         * is specified with a valid argument.
         */
        template <typename Fun>
        Derived&&
        callback(Fun&& fun) && {
            _callbacks.push_back(fun);
            return static_cast<Derived&&>(*this);
        }

        /** Return true if the positional argument occured or if it has a
         * default value, otherwise return false.
         */
        bool
        has_value() const noexcept {
            return _value || _default_val;
        }

        /** Obtain the value of this positional argument. If it didn't
         * occur in the program arguments, and if it doesn't have a default
         * value, \c std::logic_error will be thrown.
         */
        ValueT const&
        value() const {
            if (_value) {
                return *_value;
            }
            else if (_default_val) {
                return *_default_val;
            }
            else {
                throw std::logic_error{"The argument has no values"};
            }
        }

#if !defined(DOXYGEN)
        virtual bool
        is_multi() const noexcept override {
            return false;
        }

        virtual void
        parse(std::size_t pos, std::string_view const& arg) override;

        virtual void
        done() override {
            if (_value) {
                _done(_value);
            }
            else {
                _done(_default_val);
            }
        }

        virtual std::optional<std::string>
        render() const override {
            if (name()) {
                std::ostringstream out;
                if (_default_val) {
                    // This one is optional.
                    out << '[' << *name() << ']';
                }
                else {
                    out << *name();
                }
                return out.str();
            }
            else {
                return std::nullopt;
            }
        }
#endif

    private:
        void
        callback(ValueT const& val) {
            for (auto const& fun: _callbacks) {
                fun(val);
            }
        }

    private:
        std::optional<ValueT>     _default_val;
        std::optional<ValueT>     _value;
        detail::validator<ValueT> _validate;
        std::vector<
            std::function<void (ValueT const&)>
            > _callbacks;
        std::function<
            void (std::optional<ValueT> const&)
            > _done;
    };

    template <typename Derived, typename ValueT>
    struct multi_positional: public positional_base {
        using vector_type = ValueT;
        using scalar_type = typename ValueT::value_type;

    protected:
        multi_positional()
            : positional_base{}
            , _done{[](auto const&) {}} {}

        multi_positional(std::string_view name)
            : positional_base{name}
            , _done{[](auto const&) {}} {}

    public:
        /** Set an additional validator function to check if a parsed value
         * of \c ValueT is valid. The function should return true if the
         * value is valid, or false otherwise.
         */
        template <typename Fun>
        Derived&&
        validate(Fun&& fun) && {
            _validate = std::forward<Fun>(fun);
            return static_cast<Derived&&>(*this);
        }

        /** Tell the argument where to store the values when they're
         * known. The expression "T& var; ValueT const& val; var = val;"
         * must be well-formed.
         */
        template <typename T>
        Derived&&
        store_to(T& variable) && {
            _done =
                [&variable](vector_type const& value) {
                    variable = value;
                };
            return static_cast<Derived&&>(*this);
        }

        /** Tell the argument to invoke a callback function when the it is
         * specified with a valid value.
         */
        template <typename Fun>
        Derived&&
        callback(Fun&& fun) && {
            _callbacks.push_back(fun);
            return static_cast<Derived&&>(*this);
        }

        /** Obtain the value of these positional arguments, which is a
         * vector of some type. If no arguments occured in this position,
         * the vector is empty.
         */
        vector_type const&
        value() const noexcept {
            return _vector;
        }

#if !defined(DOXYGEN)
        virtual bool
        is_multi() const noexcept override {
            return true;
        }

        virtual void
        parse(std::size_t pos, std::string_view const& arg) override;

        virtual void
        done() override {
            _done(_vector);
        }

        virtual std::optional<std::string>
        render() const override {
            if (name()) {
                std::ostringstream out;
                out << *name() << "...";
                return out.str();
            }
            else {
                return std::nullopt;
            }
        }
#endif

    private:
        void
        callback(scalar_type const& val) {
            for (auto const& fun: _callbacks) {
                fun(val);
            }
        }

    private:
        vector_type                    _vector;
        detail::validator<scalar_type> _validate;
        std::vector<
            std::function<void (scalar_type const&)>
            > _callbacks;
        std::function<void (vector_type const&)> _done;
    };

    /** A positional argument. \c ValueT is the type of argument value,
     * which must be parsable with "std::istream& in; ValueT val; in >>
     * val;" with one exception: If \c ValueT is \c std::vector<T> where \c
     * T is a parsable type, the argument can appear more than once, and
     * all specified arguments will be collected in one vector.
     *
     * \c ValueT must be default-constructible and copy-constructible.
     *
     * If \c ValueT is a vector type, this class inherits \ref
     * multi_positional. Otherwise it inherits \ref single_positional.
     */
    template <typename ValueT = std::string>
    struct positional final: public std::conditional_t<
                                        detail::is_vector_v<ValueT>,
                                        multi_positional <positional<ValueT>, ValueT>,
                                        single_positional<positional<ValueT>, ValueT>
                                        > {
        static_assert(std::is_default_constructible_v<ValueT>);
        static_assert(std::is_copy_constructible_v<ValueT>);

        using base_type =
            std::conditional_t<
                detail::is_vector_v<ValueT>,
                multi_positional <positional<ValueT>, ValueT>,
                single_positional<positional<ValueT>, ValueT>
                >;

        /** Construct a positional argument that is hidden from the help
         * message.
         */
        positional() = default;

        /** Construct a positional argument with a given name, which is
         * only used in the help message.
         */
        positional(std::string_view name)
            : base_type{name} {}
    };

    // Implementation

#if !defined(DOXYGEN)
    template <typename Derived, typename ValueT>
    void
    single_positional<Derived, ValueT>::parse(std::size_t pos,
                                              std::string_view const& arg) {
        std::istringstream in{std::string{arg}};
        ValueT value;
        in >> value;
        if (in) {
            if (_validate(value)) {
                _value.emplace(std::move(value));
                callback(*_value);
                return;
            }
        }

        std::ostringstream out;
        out << "Invalid argument at position "
            << pos << ": " << arg;
        throw std::invalid_argument{out.str()};
    }
#endif

#if !defined(DOXYGEN)
    template <typename Derived, typename ValueT>
    void
    multi_positional<Derived, ValueT>::parse(std::size_t pos,
                                             std::string_view const& arg) {
        std::istringstream in{std::string{arg}};
        scalar_type value;
        in >> value;
        if (in) {
            if (_validate(value)) {
                auto const& ref = _vector.emplace_back(std::move(value));
                callback(ref);
                return;
            }
        }

        std::ostringstream out;
        out << "Invalid argument at position "
            << pos << ": " << arg;
        throw std::invalid_argument{out.str()};
    }
#endif
}
