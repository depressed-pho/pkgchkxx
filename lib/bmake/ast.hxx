#pragma once

#include <bmake/helpers.hxx>
#include <functional>
#include <memory>
#include <string>
#include <variant>
#include <vector>

namespace bmake {
    namespace ast {
        struct value;
        struct reference {
            reference();
            reference(reference&&);
            reference(reference const&);

            template <typename Name, typename Mods>
            reference(Name&& name, Mods&& mods)
                : _name{std::make_unique<value>(std::forward<Name>(name))}
                , _mods{mods
                        ? std::make_unique<value>(*std::forward<Mods>(mods))
                        : std::unique_ptr<value>{}} {}

            reference& operator= (reference&&);
            reference& operator= (reference const&);

            value const&
            name() const noexcept;

            std::optional<std::reference_wrapper<value const>>
            mods() const noexcept;

        private:
            // Need an indirection because struct value is an incomplete
            // type at this point.
            std::unique_ptr<value> _name;
            // Modifiers can only be parsed at the evaluation time, because
            // they might be indirect, e.g. ${foo:${bar}} where bar =
            // "H:Q". Note that this pointer is null when no modifiers
            // exist.
            std::unique_ptr<value> _mods;
        };

        // Can't use newtype<> because struct value must be
        // forward-declared.
        struct value: std::vector<
                          std::variant<
                              std::string,
                              ast::reference
                              >
                          > {
        private:
            using inner =
                std::vector<
                    std::variant<
                        std::string,
                        ast::reference
                        >
                    >;

        public:
            value()             = default;
            value(value const&) = default;
            value(value&&)      = default;
            value(inner const& v)
                : inner{v} {}
            value(inner&& v)
                : inner{std::move(v)} {}

            value& operator= (value const&) = default;
            value& operator= (value&&)      = default;
        };

        inline
        reference::reference()
            : _name{std::make_unique<value>()}
            , _mods{nullptr} {}

        inline
        reference::reference(reference&& ref)
            : _name{std::move(ref._name)}
            , _mods{std::move(ref._mods)} {

            ref._name = std::make_unique<value>();
        }

        inline
        reference::reference(reference const& ref)
            : _name{std::make_unique<value>(*ref._name)}
            , _mods{ref._mods
                    ? std::make_unique<value>(*ref._mods)
                    : std::unique_ptr<value>{}} {}

        inline
        reference&
        reference::operator= (reference&& ref) {
            _name = std::move(ref._name);
            _mods = std::move(ref._mods);
            ref._name = std::make_unique<value>();
            return *this;
        }

        inline
        reference&
        reference::operator= (reference const& ref) {
            _name = std::make_unique<value>(*ref._name);
            _mods = ref._mods
                  ? std::make_unique<value>(*ref._mods)
                  : std::unique_ptr<value>{};
            return *this;
        }

        value const&
        reference::name() const noexcept {
            return *_name;
        }

        std::optional<std::reference_wrapper<value const>>
        reference::mods() const noexcept {
            if (_mods) {
                return std::make_optional(std::cref(*_mods));
            }
            else {
                return std::nullopt;
            }
        }

        struct assignment {
            enum class oper {
                set,              //< \c =
                append,           //< \c +=
                set_if_undefined, //< \c ?=
                expand_then_set,  //< \c :=
                exec_then_set,    //< \c !=
            };

            value var;
            oper op;
            std::vector<value> values;
        };

        struct include {
            enum class mode {
                normal, //< \c .include
                s_mode, //< \c .sinclude
                d_mode, //< \c .dinclude
            };

            enum class location {
                system, //< \c <FILE>
                user,   //< \c "FILE"
            };

            mode mod;
            location loc;
            value path;
        };

        struct makefile;
        struct conditional {
            enum class relational_op {
                eq, //< \c ==
                ne, //< \c !=
                lt, //< \c <
                le, //< \c <=
                gt, //< \c >
                ge, //< \c >=
            };

            using defined  = newtype<value, struct defined_tag>;
            using make     = newtype<value, struct make_tag>;
            using empty    = newtype<value, struct empty_tag>;
            using exists   = newtype<value, struct exists_tag>;
            using target   = newtype<value, struct target_tag>;
            using commands = newtype<value, struct commands_tag>;
            struct comparison {
                value lhs;
                std::optional<
                    std::tuple<
                        relational_op,
                        value
                        >
                    > rhs;
            };

            using expr =
                newtype<
                    std::variant<
                        defined,
                        make,
                        empty,
                        exists,
                        target,
                        commands,
                        comparison
                        >,
                    struct expr_tag
                    >;

            template <typename T>
            struct logical_expr;

            template <typename T>
            struct not_ {
            private:
                using self = not_<T>;

            public:
                not_()            = default;
                not_(self&&)      = default;
                not_(self const&);
                not_(logical_expr<T>&&);

                self& operator= (self&&) = default;
                self& operator= (self const&);

                logical_expr<T> const&
                inner() const noexcept;

            private:
                std::unique_ptr<
                    logical_expr<T>
                    > _v;
            };

            template <typename T>
            struct and_: std::vector<logical_expr<T>> {
            private:
                using self  = and_<T>;
                using inner = std::vector<logical_expr<T>>;

            public:
                and_() = default;
                and_(self&&) = default;
                and_(self const&) = default;
                and_(inner&& v)
                    : inner{std::move(v)} {}

                self& operator= (self&&) = default;
                self& operator= (self const&) = default;
            };

            template <typename T>
            struct or_: std::vector<logical_expr<T>> {
            private:
                using self  = or_<T>;
                using inner = std::vector<logical_expr<T>>;

            public:
                or_() = default;
                or_(self&&) = default;
                or_(self const&) = default;
                or_(inner&& v)
                    : inner{std::move(v)} {}

                self& operator= (self&&) = default;
                self& operator= (self const&) = default;
            };

            template <typename T>
            using base_expr = newtype<T, struct base_expr_tag>;

            template <typename T>
            struct logical_expr: std::variant<
                                     not_<T>,
                                     and_<T>,
                                     or_<T>,
                                     base_expr<T>
                                     > {
            private:
                using self  = logical_expr<T>;
                using inner =
                    std::variant<
                        not_<T>,
                        and_<T>,
                        or_<T>,
                        base_expr<T>
                        >;

            public:
                logical_expr()            = default;
                logical_expr(self const&) = default;
                logical_expr(self&&)      = default;
                logical_expr(inner const& v)
                    : inner{v} {}
                logical_expr(inner&& v)
                    : inner{std::move(v)} {}

                self& operator= (self const&) = default;
                self& operator= (self&&)      = default;
            };

            struct if_ {
                logical_expr<expr> exp_logic;
            };

            struct ifdef {
                /// \c true for \c .ifdef, \c false for \c .ifndef
                bool is_positive;
                logical_expr<value> var_logic;
            };

            struct ifmake {
                /// \c true for \c .ifmake, \c false for \c .ifnmake
                bool is_positive;
                logical_expr<value> var_logic;
            };

            using condition =
                newtype<
                    std::variant<
                        ifdef,
                        ifmake,
                        if_
                        >,
                    struct condition_tag
                    >;

            struct branch {
                branch()         = default;
                branch(branch&&) = default;
                branch(branch const&);
                branch(condition&& cond, makefile&& contents);

                branch& operator= (branch&&) = default;
                branch& operator= (branch const&);

                condition const&
                cond() const noexcept {
                    return _cond;
                }

                makefile const&
                contents() const noexcept;

            private:
                condition _cond;
                std::unique_ptr<makefile> _contents;
            };

            conditional()              = default;
            conditional(conditional&&) = default;
            conditional(conditional const&);
            conditional(std::vector<branch>&& branches,
                        std::optional<makefile>&& else_);

            conditional& operator= (conditional&&) = default;
            conditional& operator= (conditional const&);

            std::vector<branch> const&
            branches() const noexcept {
                return _branches;
            }

            std::optional<std::reference_wrapper<makefile const>>
            else_() const noexcept;

        private:
            std::vector<branch> _branches;
            std::unique_ptr<makefile> _else; //< null, if it has no \c .else branch.
        };

        using directive =
            newtype<
                std::variant<
                    include,
                    conditional
                    // FIXME: more rules
                    >,
                struct directive_tag
                >;

        using block =
            newtype<
                std::variant<
                    directive, // FIXME: rule
                    assignment
                    >,
                struct block_tag
                >;

        // Can't use newtype<> because struct makefile must be
        // forward-declared.
        struct makefile: std::vector<block> {
        private:
            using inner = std::vector<block>;

        public:
            makefile()                = default;
            makefile(makefile const&) = default;
            makefile(makefile&&)      = default;
            makefile(inner const& v)
                : inner{v} {}
            makefile(inner&& v)
                : inner{std::move(v)} {}

            makefile& operator= (makefile const&) = default;
            makefile& operator= (makefile&&)      = default;
        };

        template <typename T>
        conditional::not_<T>::not_(self const& n)
            : _v{std::make_unique<logical_expr<T>>(*n._v)} {}

        template <typename T>
        conditional::not_<T>::not_(logical_expr<T>&& v)
            : _v{std::make_unique<logical_expr<T>>(std::move(v))} {}

        template <typename T>
        conditional::not_<T>&
        conditional::not_<T>::operator= (self const& n) {
            _v = std::make_unique<logical_expr<T>>(*n._v);
            return *this;
        }

        template <typename T>
        conditional::logical_expr<T> const&
        conditional::not_<T>::inner() const noexcept {
            return *_v;
        }

        inline
        conditional::branch::branch(branch const& br)
            : _cond    {br._cond}
            , _contents{std::make_unique<makefile>(*br._contents)} {}

        inline
        conditional::branch::branch(condition&& cond, makefile&& contents)
            : _cond    {std::move(cond)}
            , _contents{std::make_unique<makefile>(std::move(contents))} {}

        inline
        conditional::branch&
        conditional::branch::operator= (branch const& br) {
            _cond     = br._cond;
            _contents = std::make_unique<makefile>(*br._contents);
            return *this;
        }

        inline
        makefile const&
        conditional::branch::contents() const noexcept {
            return *_contents;
        }

        inline
        conditional::conditional(conditional const& cond)
            : _branches{cond._branches}
            , _else    {cond._else
                        ? std::make_unique<makefile>(*cond._else)
                        : std::unique_ptr<makefile>{}} {}

        inline
        conditional::conditional(std::vector<branch>&& branches,
                                 std::optional<makefile>&& else_)
            : _branches{std::move(branches)}
            , _else    {else_
                        ? std::make_unique<makefile>(*std::move(else_))
                        : std::unique_ptr<makefile>{}} {}

        inline
        conditional&
        conditional::operator= (conditional const& cond) {
            _branches = cond._branches;
            _else     = cond._else
                      ? std::make_unique<makefile>(*cond._else)
                      : std::unique_ptr<makefile>{};
            return *this;
        }

        inline
        std::optional<std::reference_wrapper<makefile const>>
        conditional::else_() const noexcept {
            if (_else) {
                return std::cref(*_else);
            }
            else {
                return std::nullopt;
            }
        }
    }
}
