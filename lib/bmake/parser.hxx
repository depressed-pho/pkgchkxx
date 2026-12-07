#pragma once

#include <bmake/ast.hxx>
#include <bmake/pretty.hxx>
#pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wall"
#  pragma GCC diagnostic ignored "-Wimplicit-int-conversion"
#  pragma GCC diagnostic ignored "-Wunused-parameter"
#  pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#  pragma GCC diagnostic ignored "-Wsign-conversion"
#  pragma GCC diagnostic ignored "-Wstring-conversion"
#  include <boost/parser/parser.hpp>
#pragma GCC diagnostic pop
#include <fstream>
#include <iterator>

#pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Woverloaded-shift-op-parentheses"
namespace bmake {
    namespace ast {
        namespace detail {
            namespace bp = boost::parser;
            using namespace bp::literals;

            inline bp::rule<struct makefile_p_tag, makefile> const
            makefile_p = "makefile";

            inline bp::rule<struct blocks_p_tag, makefile> const
            blocks_p = "blocks";
        }

        // reference parser
        namespace detail {
            inline bp::rule<struct reference_p_tag, reference> const
            reference_p = "variable reference";

            inline bp::rule<struct ref_name_p_tag, value> const
            ref_name_p = "referenced variable name";

            inline bp::rule<struct ref_mod_p_tag, value> const
            ref_mod_p = "reference modifier";

            inline auto const reference_p_def =
                bp::lexeme[
                    '$'_l >>
                    // FIXME: single-char ref
                    // FIXME: $(foo)
                    '{' > ref_name_p > -(':' > ref_mod_p) > '}'
                    ];

            inline auto const ref_name_p_def =
                +( reference_p
                 | +('\\'_l >> bp::char_ | bp::char_ - ':' - '}' - bp::eol)
                 );

            inline auto const ref_mod_p_def =
                +( reference_p
                 | +('\\'_l >> bp::char_ | bp::char_ - '}' - bp::eol)
                 );

            BOOST_PARSER_DEFINE_RULES(reference_p, ref_name_p, ref_mod_p);
        }

        // value parser
        namespace detail {
            struct value_p_locals {
                std::optional<char> in_quote;
            };

            inline bp::rule<struct value_p_tag, value, value_p_locals> const
            value_p = "value";

            inline bp::rule<struct expr_value_p_tag, value, value_p_locals> const
            expr_value_p = "expression value";

            inline auto const on_quote = [](auto& ctx) {
                if (auto const q = _locals(ctx).in_quote; q) {
                    if (q == _attr(ctx)) {
                        // A closing quote appeared.
                        _locals(ctx).in_quote = std::nullopt;
                    }
                }
                else {
                    // An opening quote appeared.
                    _locals(ctx).in_quote = _attr(ctx);
                }
            };
            inline auto const fail_if_in_quote = [](auto& ctx) {
                if (_locals(ctx).in_quote) {
                    _pass(ctx) = false;
                }
            };
            inline auto const fail_if_non_oper = [](auto& ctx) {
                switch (_attr(ctx)) {
                case '=':
                case '!':
                case '<':
                case '>':
                case '&':
                case '|':
                case '(':
                case ')':
                    if (_locals(ctx).in_quote) {
                        _pass(ctx) = false;
                    }
                    break;
                default:
                    _pass(ctx) = false;
                }
            };
            inline auto const to_value = [](auto&& ctx) {
                if (_locals(ctx).in_quote) {
                    _pass(ctx) = false;
                }
                else {
                    _val(ctx) = _attr(std::move(ctx));
                }
            };

            inline auto const string_segment_p =
                +( ( bp::cu('"' )[on_quote] > bp::attr('"')
                   | bp::cu('\'')[on_quote] > bp::attr('\'')
                   | ('\\'_l >> bp::char_    )
                   | ("$$"_l >> bp::attr('$'))
                   | (bp::char_
                      // A single dollar is not a part of a text.
                      - '$'
                      // Beginning of a comment.
                      - '#'_l[fail_if_in_quote]
                      // Unescaped newlines cannot appear in a text.
                      - bp::eol
                      // Whitespaces are a part of the text when quoted.
                      - bp::ws[fail_if_in_quote])
                   )
                 );
            inline auto const value_p_def =
                bp::lexeme[
                    +(string_segment_p | reference_p)
                    ][to_value];

            inline auto const expr_word_p =
                +( ( bp::cu('"' )[on_quote] > bp::attr('"')
                   | bp::cu('\'')[on_quote] > bp::attr('\'')
                   | ('\\'_l >> bp::char_    )
                   | (bp::char_
                      // A single dollar is not a part of a text.
                      - '$'
                      // Beginning of a comment.
                      - '#'_l[fail_if_in_quote]
                      // Unescaped newlines cannot appear in a text.
                      - bp::eol
                      // Whitespaces are a part of the text when quoted.
                      - bp::ws[fail_if_in_quote]
                      // Unquoted operators cannot appear here.
                      - bp::char_[fail_if_non_oper])
                   )
                );
            inline auto const expr_value_p_def =
                bp::lexeme[
                    +(expr_word_p | reference_p)
                    ][to_value];

            BOOST_PARSER_DEFINE_RULES(value_p, expr_value_p);
        }

        // assignment parser
        namespace detail {
            inline bp::rule<struct assignment_p_tag, assignment> const
            assignment_p = "variable assignment";

            inline bp::rule<struct assign_var_p_tag, value> const
            assign_var_p = "variable";

            inline boost::parser::symbols<assignment::oper> const
            assign_op_p = {
                {"=" , assignment::oper::set},
                {"+=", assignment::oper::append},
                {"?=", assignment::oper::set_if_undefined},
                {":=", assignment::oper::expand_then_set},
                {"!=", assignment::oper::exec_then_set},
            };

            inline auto const assignment_p_def =
                   assign_var_p
                >> assign_op_p
                >  *value_p
                >  (bp::eol | bp::eoi);

            inline auto const assign_var_p_def =
                +( reference_p
                 | +(bp::char_
                     - '$' // A single dollar is not a part of a variable name.
                     - '#' // Beginning of a comment.
                     - bp::ws
                     - assign_op_p)
                 );

            BOOST_PARSER_DEFINE_RULES(assignment_p, assign_var_p);
        }

        // include parser
        namespace detail {
            struct include_p_locals {
                std::optional<include::location> loc;
            };

            inline bp::rule<struct include_p_tag, include, include_p_locals> const
            include_p = "include directive";

            inline bp::rule<struct include_path_p_tag, value> const
            include_path_p = "include path";

            inline boost::parser::symbols<include::mode> const
            include_mode_p = {
                {"include" , include::mode::normal},
                {"sinclude", include::mode::s_mode},
                {"dinclude", include::mode::d_mode},
            };

            inline boost::parser::symbols<include::location> const
            include_loc_p = {
                {"<" , include::location::system},
                {"\"", include::location::user  },
            };

            inline auto const on_include_loc = [](auto& ctx) {
                _locals(ctx).loc = _attr(ctx);
            };
            inline auto const get_include_loc = [](auto& ctx) {
                return _locals(ctx).loc.value();
            };
            inline auto const to_include = [](auto& ctx) {
                auto&& [mod, path] = _attr(ctx);
                return include{
                    std::move(mod),
                    _locals(ctx).loc.value(),
                    std::move(path)
                };
            };

            inline auto const close_include_loc_p =
                bp::switch_(get_include_loc)
                (include::location::system, '>'_l)
                (include::location::user  , '"'_l);

            inline auto const include_path_p_def =
                +( reference_p
                 | +( '\\'_l >> bp::char_
                    | bp::char_ - close_include_loc_p - bp::eol
                    )
                 );

            inline auto const include_p_def =
                ( '.'
                  >> include_mode_p
                  >  bp::lexeme[
                         include_loc_p[on_include_loc]
                       > include_path_p
                       > close_include_loc_p
                       ]
                  >  (bp::eol | bp::eoi)
                )[to_include];

            BOOST_PARSER_DEFINE_RULES(include_p, include_path_p);
        }

        // conditional parser
        namespace detail {
            inline bp::rule<struct expr_p_tag, conditional::expr> const
            expr_p = "expression";

            inline bp::rule<struct func_arg_p_tag, value> const
            func_arg_p = "conditional function argument";

            inline bp::rule<struct comparison_p_tag, conditional::comparison> const
            comparison_p = "comparison";

            template <typename T>
            auto const func_to_expr = [](value&& v) {
                return conditional::expr{T{std::move(v)}};
            };

            inline auto const apply_f2e = [](auto&& attr) {
                auto&& [f2e, val] = attr;
                return f2e(std::move(val));
            };

            inline boost::parser::symbols<
                       std::function<
                           conditional::expr (value&&)
                           >
                       > const
            func_p = {
                {"defined" , func_to_expr<conditional::defined >},
                {"make"    , func_to_expr<conditional::make    >},
                {"empty"   , func_to_expr<conditional::empty   >},
                {"exists"  , func_to_expr<conditional::exists  >},
                {"target"  , func_to_expr<conditional::target  >},
                {"commands", func_to_expr<conditional::commands>},
            };

            inline boost::parser::symbols<conditional::relational_op> const
            relational_op_p = {
                {"==", conditional::relational_op::eq},
                {"!=", conditional::relational_op::ne},
                {"<" , conditional::relational_op::lt},
                {"<=", conditional::relational_op::le},
                {">" , conditional::relational_op::gt},
                {">=", conditional::relational_op::ge},
            };

            inline auto const func_arg_p_def =
                bp::lexeme[
                      '('_l
                    > +( reference_p
                       | +('\\'_l >> bp::char_ | bp::char_ - ')' - bp::eol)
                       )
                    > ')'_l
                    ];

            // We cannot use value_p here, because it would eat the
            // terminating ')'. A value that can appear here must not
            // contain any unquoted parentheses or unquoted operators.
            inline auto const comparison_p_def =
                  expr_value_p
                > -(relational_op_p > expr_value_p);

            inline auto const expr_p_def =
                  bp::transform(apply_f2e)[func_p > func_arg_p]
                | comparison_p;

            BOOST_PARSER_DEFINE_RULES(expr_p, func_arg_p, comparison_p);
        }
        namespace detail {
            /* This is the grammar for the logical expression (in ABNF):
             *
             *   logical-expr = or-expr
             *   or-expr      = and-expr *("||" and-expr)
             *   and-expr     = term *("&&" term)
             *   term         = "(" logical-expr ")"
             *                / "!" term
             *                / leaf
             *
             * But we can't use bp::rule for logical_expr<T> because it's a
             * class template. And since it's also a recursive type things
             * get very complicated without bp::rule. We could roll our own
             * variant of bp::rule that supports class templates, but it's
             * seriously a lot of work. In our case T is either a
             * conditional::expr or a value, so we resort to writing the
             * same set of parsers twice...
             */
            inline bp::rule<
                struct logical_expr_p_of_expr_tag,
                conditional::logical_expr<conditional::expr>> const
            logical_expr_p_of_expr = "logical expression";

            inline bp::rule<
                struct logical_expr_p_of_value_tag,
                conditional::logical_expr<value>> const
            logical_expr_p_of_value = "logical expression";

            inline bp::rule<
                struct not_p_of_expr_tag,
                conditional::logical_expr<conditional::expr>> const
            not_p_of_expr = "NOT expression";

            inline bp::rule<
                struct not_p_of_value_tag,
                conditional::logical_expr<value>> const
            not_p_of_value = "NOT expression";

            inline bp::rule<
                struct and_p_of_expr_tag,
                conditional::logical_expr<conditional::expr>> const
            and_p_of_expr = "AND expression";

            inline bp::rule<
                struct and_p_of_value_tag,
                conditional::logical_expr<value>> const
            and_p_of_value = "AND expression";

            inline bp::rule<
                struct or_p_of_expr_tag,
                conditional::logical_expr<conditional::expr>> const
            or_p_of_expr = "OR expression";

            inline bp::rule<
                struct or_p_of_value_tag,
                conditional::logical_expr<value>> const
            or_p_of_value = "OR expression";

            inline bp::rule<
                struct paren_p_of_expr_tag,
                conditional::logical_expr<conditional::expr>> const
            paren_p_of_expr = "parenthesis expression";

            inline bp::rule<
                struct paren_p_of_value_tag,
                conditional::logical_expr<value>> const
            paren_p_of_value = "parenthesis expression";

            inline auto const logical_expr_p_of_expr_def  = not_p_of_expr;
            inline auto const logical_expr_p_of_value_def = not_p_of_value;

            template <typename T>
            auto const to_not = [](auto&& le) {
                return conditional::logical_expr<T>{
                    conditional::not_<T>{std::move(le)}
                };
            };
            inline auto const not_p_of_expr_def =
                  bp::transform(to_not<conditional::expr>)[
                      '!'_l > and_p_of_expr
                      ]
                | and_p_of_expr;
            inline auto const not_p_of_value_def =
                  bp::transform(to_not<value>)[
                      '!'_l > and_p_of_value
                      ]
                | and_p_of_value;

            template <typename T>
            auto const to_and = [](auto&& les) {
                if (les.size() == 1) {
                    return les[0];
                }
                else {
                    return conditional::logical_expr<T>{
                        conditional::and_<T>(std::move(les))
                    };
                }
            };
            inline auto const and_p_of_expr_def =
                bp::transform(to_and<conditional::expr>)[
                    or_p_of_expr > *("&&" > or_p_of_expr)
                    ];
            inline auto const and_p_of_value_def =
                bp::transform(to_and<value>)[
                    or_p_of_value > *("&&" > or_p_of_value)
                    ];

            template <typename T>
            auto const to_or = [](auto&& les) {
                if (les.size() == 1) {
                    return les[0];
                }
                else {
                    return conditional::logical_expr<T>{
                        conditional::or_<T>(std::move(les))
                    };
                }
            };
            inline auto const or_p_of_expr_def =
                bp::transform(to_or<conditional::expr>)[
                    paren_p_of_expr > *("||" > paren_p_of_expr)
                    ];
            inline auto const or_p_of_value_def =
                bp::transform(to_or<value>)[
                    paren_p_of_value > *("||" > paren_p_of_value)
                    ];

            template <typename T>
            inline auto const to_base_expr = [](auto&& expr) {
                return conditional::logical_expr<T>{
                    conditional::base_expr<T>(std::move(expr))
                };
            };
            inline auto const paren_p_of_expr_def =
                  ('(' > logical_expr_p_of_expr > ')')
                | bp::transform(to_base_expr<conditional::expr>)[
                    expr_p
                    ];
            inline auto const paren_p_of_value_def =
                  ('(' > logical_expr_p_of_value > ')')
                | bp::transform(to_base_expr<value>)[
                    // We cannot use value_p here, because it would eat the
                    // terminating ')'. A value that can appear here must
                    // not contain any unquoted parentheses or unquoted
                    // operators.
                    expr_value_p
                    ];

            BOOST_PARSER_DEFINE_RULES(
                logical_expr_p_of_expr, logical_expr_p_of_value,
                not_p_of_expr         , not_p_of_value,
                and_p_of_expr         , and_p_of_value,
                or_p_of_expr          , or_p_of_value,
                paren_p_of_expr       , paren_p_of_value);

            inline auto const to_if = [](auto&& exp_logic) {
                return conditional::if_{std::move(exp_logic)};
            };
            inline auto const if_p =
                bp::transform(to_if)[logical_expr_p_of_expr];

            /** \c is_positive denotes whether the condition is negated or
             * not, e.g. \c .ifdef (true) or \c .ifndef (false).
             */
            inline auto
            ifdef_p(bool const is_positive) {
                static auto const to_ifdef = [=](auto&& var_logic) {
                    return conditional::ifdef{
                        is_positive, std::move(var_logic)
                    };
                };
                return bp::transform(to_ifdef)[logical_expr_p_of_value];
            }

            /** \c is_positive denotes whether the condition is negated or
             * not, e.g. \c .ifmake (true) or \c .ifnmake (false).
             */
            inline auto
            ifmake_p(bool const is_positive) {
                static auto const to_ifmake = [=](auto&& var_logic) {
                    return conditional::ifmake{
                        is_positive, std::move(var_logic)
                    };
                };
                return bp::transform(to_ifmake)[logical_expr_p_of_value];
            }

            /** \c is_first denotes whether the condition is in the first
             * branch in a chain (.if/.ifdef/...) or not
             * (.elif/.elifdef/...).
             */
            inline auto
            condition_p(bool const is_first) {
                static auto const cond_token = [=](auto const& token) {
                    return bp::lexeme[
                                  bp::switch_(is_first)
                                  (true , bp::eps)
                                  (false, "el"_l )
                               >> bp::lit(token)
                             ];
                };
                static auto const to_cond = [](auto&& variant) {
                    return conditional::condition{std::move(variant)};
                };
                return bp::transform(to_cond)[
                       '.'
                    >> ( cond_token("ifdef"  ) > ifdef_p (true )
                       | cond_token("ifndef" ) > ifdef_p (false)
                       | cond_token("ifmake" ) > ifmake_p(true )
                       | cond_token("ifnmake") > ifmake_p(false)
                       | cond_token("if"     ) > if_p
                       )
                    >  bp::eol // eoi is an error here.
                    ];
            }

            /** \c is_first denotes whether the branch is the first one in
             * a chain (.if/.ifdef/...) or not (.elif/.elifdef/...).
             */
            inline auto
            cond_branch_p(bool const is_first) {
                static auto const to_branch = [](auto&& tuple) {
                    auto&& [cond, contents] = tuple;
                    return conditional::branch{
                        std::move(cond),
                        std::move(contents)
                    };
                };
                return bp::transform(to_branch)[
                      condition_p(is_first)
                      // blocks_p eats up everything but unnested ".elif*",
                      // ".else", or ".endif".
                    > blocks_p
                    ];
            }
        }
        namespace detail {
            inline bp::rule<struct conditional_p_tag, conditional> const
            conditional_p = "conditional block";

            inline bp::rule<struct cond_else_p_tag, makefile> const
            else_p = ".else block";

            inline auto const else_p_def =
                   '.'_l
                >> "else"
                >  bp::eol // eoi is an error here.
                >  blocks_p;

            inline auto const endif_p =
                   '.'_l
                >> "endif"
                >  (bp::eol | bp::eoi);

            inline auto const conditional_p_def =
                  (cond_branch_p(true) > *cond_branch_p(false))
                > -else_p
                > endif_p;

            BOOST_PARSER_DEFINE_RULES(conditional_p, else_p);
        }

        // directive parser
        namespace detail {
            inline bp::rule<struct directive_p_tag, directive> const
            directive_p = "directive";

            auto const directive_p_def =
                // FIXME: more directives
                  include_p
                | conditional_p;

            BOOST_PARSER_DEFINE_RULES(directive_p);
        }

        // block parser
        namespace detail {
            inline bp::rule<struct block_p_tag, block> const
            block_p = "assignment, rule, or directive";

            auto const block_p_def =
                directive_p | assignment_p; // FIXME: rule

            BOOST_PARSER_DEFINE_RULES(block_p);
        }

        // makefile parser
        namespace detail {
            inline auto const blocks_p_def =
                *(bp::eol | block_p);

            inline auto const makefile_p_def =
                  bp::eoi
                | bp::eps > (bp::eol | block_p) > makefile_p;

            BOOST_PARSER_DEFINE_RULES(blocks_p, makefile_p);
        }
    }

    inline ast::makefile
    parse(std::filesystem::path const& file) {
        namespace bp = boost::parser;

        std::ifstream in{file};
        in.exceptions(std::ios_base::badbit);

        std::string const contents{std::istreambuf_iterator<char>{in}, {}};
        auto const error_handler =
            bp::callback_error_handler{
                file.string(),
                [](auto const& msg) {
                    throw std::runtime_error{msg};
                }};
        auto const skipper =
              (bp::ws - bp::eol)
            | '#' >> *(bp::char_ - bp::eol);
        return bp::parse(
                   contents,
                   bp::with_error_handler(ast::detail::blocks_p, error_handler),
                   skipper,
                   bp::trace::on).value();
    }
}
#pragma GCC diagnostic pop
