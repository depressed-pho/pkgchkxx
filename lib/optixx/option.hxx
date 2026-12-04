#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <optixx/helpers.hxx>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <variant>
#include <vector>

namespace optixx {
    namespace detail {
        struct option_name {
            option_name(char short_name)
                : _name{short_name} {}

            option_name(std::string_view long_name)
                : _name{long_name} {}

            friend std::ostream&
            operator<< (std::ostream& out, option_name const& name) {
                return std::visit(
                    [&out](auto&& arg) -> std::ostream& {
                        using Arg = std::decay_t<decltype(arg)>;
                        if constexpr (std::is_same_v<Arg, char>) {
                            return out << '-' << arg;
                        }
                        else {
                            return out << "--" << arg;
                        }
                    }, name._name);
            }

        private:
            std::variant<
                char,            // short
                std::string_view // long
                > _name;
        };
    }

    struct option_base {
    protected:
        option_base(std::string_view opt_names);

    public:
        virtual ~option_base() = default;

#if !defined(DOXYGEN)
        std::vector<char> const&
        short_names() const noexcept {
            return _short_names;
        }

        std::vector<std::string_view> const&
        long_names() const noexcept {
            return _long_names;
        }

        bool
        hidden() const noexcept {
            return _hidden || !_help;
        }

        virtual bool
        parse(detail::option_name const& name,
              std::optional<std::string_view> const& arg) = 0;

        virtual void
        done() = 0;

        virtual std::vector<std::string>
        render_names(std::size_t term_width) const = 0;

        virtual std::string
        render_help() const = 0;
#endif

    protected:
        void
        set_hidden(bool b) {
            _hidden = b;
        }

        void
        set_help(std::string_view str) {
            _help = str;
        }

        std::string_view const&
        help() const {
            return _help.value();
        }

    private:
        std::vector<char>               _short_names;
        std::vector<std::string_view>   _long_names;
        bool                            _hidden;
        std::optional<std::string_view> _help;
    };

    // NOTE: When we switch to C++23 we would be using "deduced this"
    // instead of this CRTP hack.
    template <typename Derived, typename ValueT>
    struct single_option: public option_base {
    protected:
        single_option(std::string_view opt_names)
            : option_base{opt_names}
            , _done{[](auto const&) {}} {}

    public:
        /** Set a default value for the option, which will be used if none
         * occurs in the program arguments.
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

        /** Set an implicit value for the option, which will be used if the
         * option occurs without arguments, e.g. "--foo" as opposed to
         * "--foo=arg".
         */
        Derived&&
        implicit_val(ValueT const& value) && {
            if (!_validate(value)) {
                throw std::invalid_argument{
                    "Validator returned false for the given implicit value"};
            }
            _implicit_val.emplace(value);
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
            if (_implicit_val) {
                if (!_validate(*_implicit_val)) {
                    throw std::invalid_argument{
                        "Validator returned false for the given implicit value"};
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
                        // Default-initialise the variable to clear it.
                        variable = T{};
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

        /** Return true if the option occured in the program arguments or
         * if it has a default value, otherwise return false.
         */
        bool
        has_value() const noexcept {
            return _value || _default_val;
        }

        /** Converting to bool is same as calling has_value(). */
        explicit operator bool () const noexcept {
            return has_value();
        }

        /** Obtain the value of this option. If it didn't occur in the
         * program arguments, and if it doesn't have a default value, \c
         * std::runtime_error will be thrown.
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
                throw std::runtime_error{"The option has no values"};
            }
        }

#if !defined(DOXYGEN)
        virtual bool
        parse(detail::option_name const& name,
              std::optional<std::string_view> const& arg) override;

        virtual void
        done() override {
            if (_value) {
                _done(_value);
            }
            else {
                _done(_default_val);
            }
        }

        virtual std::string
        render_help() const override;
#endif

    protected:
#if !defined(DOXYGEN)
        bool
        is_implicit() const {
            return _implicit_val.has_value();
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
        std::optional<ValueT>     _implicit_val;
        std::optional<ValueT>     _value;
        detail::validator<ValueT> _validate;
        std::vector<
            std::function<void (ValueT const&)>
            > _callbacks;
        std::function<
            void (std::optional<ValueT> const&)
            > _done;
    };

    // NOTE: When we switch to C++23 we would be using "deduced this"
    // instead of this CRTP hack.
    template <typename Derived, typename ValueT>
    struct multi_option: public option_base {
        using vector_type = ValueT;
        using scalar_type = typename ValueT::value_type;

    protected:
        multi_option(std::string_view opt_names)
            : option_base{opt_names}
            , _done{[](auto const&) {}} {}

    public:
        /** Set an implicit value for the option, which will be used if the
         * option occurs without arguments, e.g. "--foo" as opposed to
         * "--foo=arg".
         */
        Derived&&
        implicit_val(scalar_type const& value) && {
            if (!_validate(value)) {
                throw std::invalid_argument{
                    "Validator returned false for the given implicit value"};
            }
            _implicit_val.emplace(value);
            return static_cast<Derived&&>(*this);
        }

        /** Set an additional validator function to check if a parsed value
         * of \c ValueT::value_type is valid. The function should return
         * true if the value is valid, or false otherwise.
         */
        template <typename Fun>
        Derived&&
        validate(Fun&& fun) && {
            _validate = std::forward<Fun>(fun);
            if (_implicit_val) {
                if (!_validate(*_implicit_val)) {
                    throw std::invalid_argument{
                        "Validator returned false for the given implicit value"};
                }
            }
            return static_cast<Derived&&>(*this);
        }

        /** Tell the option where to store the values when they're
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

        /** Tell the option to invoke a callback function when the option
         * is specified with a valid argument.
         */
        template <typename Fun>
        Derived&&
        callback(Fun&& fun) && {
            _callbacks.push_back(fun);
            return static_cast<Derived&&>(*this);
        }

        /** Obtain the value of this option, which is a vector of some
         * type. If the option didn't occur in the program arguments, the
         * vector is empty.
         */
        vector_type const&
        value() const noexcept {
            return _vector;
        }

#if !defined(DOXYGEN)
        virtual bool
        parse(detail::option_name const& name,
              std::optional<std::string_view> const& arg) override;

        virtual void
        done() override {
            _done(_vector);
        }

        virtual std::string
        render_help() const override;
#endif

    protected:
#if !defined(DOXYGEN)
        bool
        is_implicit() const {
            return _implicit_val.has_value();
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
        std::optional<scalar_type>     _implicit_val;
        vector_type                    _vector;
        detail::validator<scalar_type> _validate;
        std::vector<
            std::function<void (scalar_type const&)>
            > _callbacks;
        std::function<void (vector_type const&)> _done;
    };

    /** A program option always takes an argument, e.g. "-o ARG" and
     * "--foo=ARG". "--foo ARG" is also allowed. "-oARG" is allowed too as
     * long as "-A" is not a valid option.
     *
     * \c ValueT is the type of argument value, which must be parsable with
     * "std::istream& in; ValueT val; in >> val;" with one exception: If \c
     * ValueT is \c std::vector<T> where \c T is a parsable type, the
     * option can appear more than once, and all specified values will be
     * collected in one vector. In other cases the last specified value
     * will overwrite all preceding ones.
     *
     * \c ValueT must be default-constructible and copy-constructible.
     *
     * If \c ValueT is a vector type, this class inherits \ref
     * multi_option. Otherwise it inherits \ref single_option.
     */
    template <typename ValueT = std::string>
    struct option final: public std::conditional_t<
                                    detail::is_vector_v<ValueT>,
                                    multi_option <option<ValueT>, ValueT>,
                                    single_option<option<ValueT>, ValueT>
                                    > {
        static_assert(std::is_default_constructible_v<ValueT>);
        static_assert(std::is_copy_constructible_v<ValueT>);

        using base_type =
            std::conditional_t<
                detail::is_vector_v<ValueT>,
                multi_option <option<ValueT>, ValueT>,
                single_option<option<ValueT>, ValueT>
                >;

        /** Construct an option with a comma-separated list of option names
         * and the name of argument. The latter is only used in the help
         * message.
         */
        option(std::string_view opt_names, std::string_view arg_name = "ARG")
            : base_type{opt_names}
            , _arg_name{arg_name} {

            if (arg_name.empty()) {
                throw std::invalid_argument{"Argument names must be non-empty"};
            }
        }

    public:
        /** Tell the option not to show up in the help message. */
        option<ValueT>&&
        hidden() && {
            option_base::set_hidden(true);
            return std::move(*this);
        }

        /** Set a help message for the option. */
        option<ValueT>&&
        help(std::string_view str) && {
            option_base::set_help(str);
            return std::move(*this);
        }

#if !defined(DOXYGEN)
        virtual std::vector<std::string>
        render_names(std::size_t term_width) const override;
#endif

    private:
        std::string_view _arg_name;
    };

    /** A program flag takes no arguments, e.g. "-o" and "--foo". Short
     * flags can be combined with other short ones, such as "-ab" where
     * "-b" is a valid option.
     */
    struct flag final: public option_base {
        /** Construct a flag with a comma-separated list of option
         * names.
         */
        flag(std::string_view opt_names)
            : option_base{opt_names}
            , _value{false}
            , _done{[](bool) {}} {}

    public:
        /** Tell the flag not to show up in the help message. */
        flag&&
        hidden() && {
            option_base::set_hidden(true);
            return std::move(*this);
        }

        /** Set a help message for the flag. */
        flag&&
        help(std::string_view str) && {
            option_base::set_help(str);
            return std::move(*this);
        }

        /** Tell the flag where to store the value when it's known. The
         * expression "T& variable; bool value; variable = value;" must be
         * well-formed.
         */
        template <typename T>
        flag&&
        store_to(T& variable) && {
            _done =
                [&variable](bool value) {
                    variable = value;
                };
            return std::move(*this);
        }

        /** Tell the flag to invoke a callback function when it occurs in
         * the program arguments.
         */
        template <typename Fun>
        flag&&
        callback(Fun&& fun) && {
            _callbacks.push_back(fun);
            return std::move(*this);
        }

        /** Obtain the value of this flag. The value is \c true if the
         * option didn't occur in the program arguments, or \c false
         * otherwise.
         */
        bool
        value() const noexcept {
            return _value;
        }

        /** Converting to bool is same as calling value(). */
        operator bool () const noexcept {
            return value();
        }

#if !defined(DOXYGEN)
        virtual bool
        parse(detail::option_name const&,
              std::optional<std::string_view> const&) override {
            _value = true;
            callback();
            return false;
        }

        virtual void
        done() override {
            _done(_value);
        }

        virtual std::vector<std::string>
        render_names(std::size_t term_width) const override;

        virtual std::string
        render_help() const override {
            return std::string(option_base::help());
        }
#endif

    private:
        void
        callback() {
            for (auto const& fun: _callbacks) {
                fun();
            }
        }

    private:
        bool _value;
        std::vector<std::function<void ()>> _callbacks;
        std::function<void (bool)> _done;
    };

    // Implementation

    inline
    option_base::option_base(std::string_view opt_names)
        : _hidden{false} {

        for (std::size_t pos = 0; pos < opt_names.length(); ) {
            auto const next_comma = opt_names.find(',', pos);
            auto const name =
                next_comma == std::string_view::npos
                ? opt_names.substr(pos)
                : opt_names.substr(pos, next_comma - pos);

            switch (name.length()) {
            case 0:
                throw std::invalid_argument{"Option names must not be empty"};

            case 1:
                if (name[0] == '-') {
                    throw std::invalid_argument{"Short option names cannot be hyphens"};
                }
                else {
                    _short_names.push_back(name[0]);
                }
                break;

            default:
                if (name.find('=') == std::string_view::npos) {
                    _long_names.push_back(name);
                }
                else {
                    throw std::invalid_argument{
                        "Long option names cannot contain equal signs"};
                }
            }
            pos += name.length() + 1;
        }
    }

#if !defined(DOXYGEN)
    template <typename Derived, typename ValueT>
    bool
    single_option<Derived, ValueT>::parse(detail::option_name const& name,
                                          std::optional<std::string_view> const& arg) {
        if (arg) {
            // An argument is given. Parse it.
            std::istringstream in{std::string{*arg}};
            ValueT value;
            in >> value;
            if (in) {
                if (_validate(value)) {
                    _value.emplace(std::move(value));
                    callback(*_value);
                    return true;
                }
            }

            std::ostringstream out;
            out << "Invalid argument for option "
                << name << ": " << *arg;
            throw std::invalid_argument{out.str()};
        }
        else if (_implicit_val) {
            // No arguments are given but it's optional.
            _value = _implicit_val;
            callback(*_value);
            return false;
        }
        else {
            std::ostringstream out;
            out << "Missing argument for option " << name;
            throw std::invalid_argument{out.str()};
        }
    }

    template <typename Derived, typename ValueT>
    std::string
    single_option<Derived, ValueT>::render_help() const {
        std::ostringstream out;
        out << help();
        if (_implicit_val) {
            if (_default_val) {
                out << " (implicit: " << *_implicit_val << ')';
            }
            else {
                out << " (default: " << *_implicit_val << ')';
            }
        }
        if (_default_val) {
            out << " (default: " << *_default_val << ')';
        }
        return out.str();
    }
#endif

#if !defined(DOXYGEN)
    template <typename Derived, typename ValueT>
    bool
    multi_option<Derived, ValueT>::parse(detail::option_name const& name,
                                         std::optional<std::string_view> const& arg) {
        if (arg) {
            // An argument is given. Parse it.
            std::istringstream in{std::string{*arg}};
            scalar_type value;
            in >> value;
            if (in) {
                if (_validate(value)) {
                    auto const& ref = _vector.emplace_back(std::move(value));
                    callback(ref);
                    return true;
                }
            }

            std::ostringstream out;
            out << "Invalid argument for option "
                << name << ": " << *arg;
            throw std::invalid_argument{out.str()};
        }
        else if (_implicit_val) {
            // No arguments are given but it's optional.
            auto const& ref = _vector.emplace_back(*_implicit_val);
            callback(ref);
            return false;
        }
        else {
            std::ostringstream out;
            out << "Missing argument for option " << name;
            throw std::invalid_argument{out.str()};
        }
    }

    template <typename Derived, typename ValueT>
    std::string
    multi_option<Derived, ValueT>::render_help() const {
        std::ostringstream out;
        out << help();
        if (_implicit_val) {
            out << " (default: " << *_implicit_val << ')';
        }
        return out.str();
    }
#endif

#if !defined(DOXYGEN)
    template <typename ValueT>
    std::vector<std::string>
    option<ValueT>::render_names(std::size_t term_width) const {
        /* The "=ARG" part only appears on the last name:
         *   -a, -b, --foo, --bar[=ARG]  if implicit,
         *   -a, -b, --foo, --bar=ARG    otherwise.
         */
        using namespace std::literals;

        std::vector<
            std::tuple<
                bool, // true if long, false if short
                std::string
                >> opts;
        for (auto const& name: base_type::short_names()) {
            opts.emplace_back(false, "-"s + name);
        }
        for (auto const& name: base_type::long_names()) {
            opts.emplace_back(true, "--"s + std::string(name));
        }

        std::string const arg =
            base_type::is_implicit()
            ? '[' + std::string(_arg_name) + ']'
            :       std::string(_arg_name);

        std::vector<std::string> lines;
        std::string line;
        bool is_first = true;
        for (auto it = opts.begin(); it != opts.end(); it++) {
            bool const is_last    = it + 1 == opts.end();
            std::string const opt =
                is_last &&  std::get<0>(*it) ? std::get<1>(*it) + '=' + arg :
                is_last && !std::get<0>(*it) ? std::get<1>(*it) + ' ' + arg :
                                               std::get<1>(*it);
            if (is_first || line.length() + 2 + opt.length() <= term_width) {
                // This option fits the line.
                if (is_first) {
                    is_first = false;
                }
                else {
                    line += ", ";
                }
                line += opt;
            }
            else {
                // It doesn't fit. Flush the buffered line.
                lines.push_back(line);
                line = opt;
            }
        }
        lines.push_back(line);
        return lines;
    }
#endif

#if !defined(DOXYGEN)
    inline std::vector<std::string>
    flag::render_names(std::size_t term_width) const {
        using namespace std::literals;

        std::vector<std::string> opts;
        for (auto const& name: short_names()) {
            opts.push_back("-"s + name);
        }
        for (auto const& name: long_names()) {
            opts.push_back("--"s + std::string(name));
        }

        std::vector<std::string> lines;
        std::string line;
        bool is_first = true;
        for (auto const& opt: opts) {
            if (is_first || line.length() + 2 + opt.length() <= term_width) {
                // This option fits the line.
                if (is_first) {
                    is_first = false;
                }
                else {
                    line += ", ";
                }
                line += opt;
            }
            else {
                // It doesn't fit. Flush the buffered line.
                lines.push_back(line);
                line = opt;
            }
        }
        lines.push_back(line);
        return lines;
    }
#endif
}
