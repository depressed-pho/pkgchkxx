#pragma once

#include <bmake/ast.hxx>
#include <ostream>

namespace bmake {
    namespace ast {
        namespace detail {
            template <typename Vector>
            struct ppr_vector {
                ppr_vector(Vector const& vec)
                    : _vec{vec} {}

                friend std::ostream&
                operator<< (std::ostream& out, ppr_vector const& v) {
                    out << '[';
                    bool is_first = true;
                    for (auto const& e: v._vec) {
                        if (is_first) {
                            is_first = false;
                        }
                        else {
                            out << ", ";
                        }
                        out << e;
                    }
                    out << ']';
                    return out;
                }

            private:
                Vector const& _vec;
            };

            template <typename Variant>
            struct ppr_variant {
                ppr_variant(Variant const& var)
                    : _var{var} {};

                friend std::ostream&
                operator<< (std::ostream& out, ppr_variant const& v) {
                    std::visit(
                        [&](auto const& c) {
                            out << c;
                        }, v._var);
                    return out;
                }

            private:
                Variant const& _var;
            };
        }

        // Forward declarations

        inline std::ostream&
        operator<< (std::ostream& out, value const& val);

        inline std::ostream&
        operator<< (std::ostream& out, makefile const& mk);

        template <typename T>
        inline std::ostream&
        operator<< (std::ostream& out, conditional::logical_expr<T> const& le);

        // Implementation

        inline std::ostream&
        operator<< (std::ostream& out, reference const& ref) {
            out << "Ref { name = "
                << ref.name();
            if (auto const& mods = ref.mods(); mods) {
                out << ", mods = "
                    << *mods;
            }
            out << '}';
            return out;
        }

        inline std::ostream&
        operator<< (std::ostream& out, value const& val) {
            out << "Val [";
            bool is_first = true;
            for (auto const& v: val) {
                if (is_first) {
                    is_first = false;
                }
                else {
                    out << ", ";
                }
                std::visit(
                    [&](auto const& v_) {
                        if constexpr (std::is_same_v<std::decay_t<decltype(v_)>, std::string>) {
                            out << '"';
                            for (char const c: v_) {
                                switch (c) {
                                case '\\': out << "\\\\"; break;
                                case '"':  out << "\\\""; break;
                                default:   out << c;
                                }
                            }
                            out << '"';
                        }
                        else {
                            out << v_;
                        }
                    }, v);
            }
            out << ']';
            return out;
        }

        inline std::ostream&
        operator<< (std::ostream& out, assignment::oper op) {
            switch (op) {
            case assignment::oper::set:              return out << "=";
            case assignment::oper::append:           return out << "+=";
            case assignment::oper::set_if_undefined: return out << "?=";
            case assignment::oper::expand_then_set:  return out << ":=";
            case assignment::oper::exec_then_set:    return out << "!=";
            default:
                std::abort(); // unreachable
            }
        }

        inline std::ostream&
        operator<< (std::ostream& out, assignment const& a) {
            return out << "Assign(" << a.var
                       << ' ' << a.op
                       << ' ' << detail::ppr_vector{a.values}
                       << ')';
        }

        inline std::ostream&
        operator<< (std::ostream& out, include::mode mod) {
            switch (mod) {
            case include::mode::normal:
                return out << "normal";
            case include::mode::s_mode:
                return out << "s_mode";
            case include::mode::d_mode:
                return out << "d_mode";
            default:
                std::abort(); // unreachable
            }
        }

        inline std::ostream&
        operator<< (std::ostream& out, include::location loc) {
            switch (loc) {
            case include::location::system:
                return out << "system";
            case include::location::user:
                return out << "user";
            default:
                std::abort(); // unreachable
            }
        }

        inline std::ostream&
        operator<< (std::ostream& out, include const& inc) {
            return out << "Inc { mod = " << inc.mod
                       << ", loc = " << inc.loc
                       << ", path = " << inc.path
                       << '}';
        }

        inline std::ostream&
        operator<< (std::ostream& out, conditional::relational_op op) {
            switch (op) {
            case conditional::relational_op::eq: return out << "==";
            case conditional::relational_op::ne: return out << "!=";
            case conditional::relational_op::lt: return out << "<";
            case conditional::relational_op::le: return out << "<=";
            case conditional::relational_op::gt: return out << ">";
            case conditional::relational_op::ge: return out << ">=";
            default:
                std::abort(); // unreachable
            }
        }

        inline std::ostream&
        operator<< (std::ostream& out, conditional::defined const& d) {
            return out << "defined(" << d.inner() << ')';
        }

        inline std::ostream&
        operator<< (std::ostream& out, conditional::make const& m) {
            return out << "make(" << m.inner() << ')';
        }

        inline std::ostream&
        operator<< (std::ostream& out, conditional::empty const& e) {
            return out << "empty(" << e.inner() << ')';
        }

        inline std::ostream&
        operator<< (std::ostream& out, conditional::exists const& e) {
            return out << "exists(" << e.inner() << ')';
        }

        inline std::ostream&
        operator<< (std::ostream& out, conditional::target const& t) {
            return out << "target(" << t.inner() << ')';
        }

        inline std::ostream&
        operator<< (std::ostream& out, conditional::commands const& c) {
            return out << "commands(" << c.inner() << ')';
        }

        inline std::ostream&
        operator<< (std::ostream& out, conditional::comparison const& cmp) {
            if (cmp.rhs) {
                auto const& [op, rhs] = *cmp.rhs;
                return out << cmp.lhs << ' ' << op << ' ' << rhs;
            }
            else {
                return out << cmp.lhs;
            }
        }

        inline std::ostream&
        operator<< (std::ostream& out, conditional::expr const& exp) {
            return out << detail::ppr_variant{exp.inner()};
        }

        template <typename T>
        inline std::ostream&
        operator<< (std::ostream& out, conditional::not_<T> const& n) {
            return out << '!' << n.inner();
        }

        template <typename T>
        inline std::ostream&
        operator<< (std::ostream& out, conditional::and_<T> const& a) {
            bool is_first = true;
            for (auto const& le: a) {
                if (is_first) {
                    is_first = false;
                }
                else {
                    out << " && ";
                }
                out << le;
            }
            return out;
        }

        template <typename T>
        inline std::ostream&
        operator<< (std::ostream& out, conditional::or_<T> const& o) {
            bool is_first = true;
            for (auto const& le: o) {
                if (is_first) {
                    is_first = false;
                }
                else {
                    out << " || ";
                }
                out << le;
            }
            return out;
        }

        template <typename T>
        inline std::ostream&
        operator<< (std::ostream& out, conditional::base_expr<T> const& exp) {
            return out << exp.inner();
        }

        template <typename T>
        inline std::ostream&
        operator<< (std::ostream& out, conditional::logical_expr<T> const& le) {
            return out << detail::ppr_variant{le};
        }

        inline std::ostream&
        operator<< (std::ostream& out, conditional::if_ const& i) {
            return out << "if(" << i.exp_logic << ')';
        }

        inline std::ostream&
        operator<< (std::ostream& out, conditional::ifdef const& i) {
            return out << (i.is_positive ? "ifdef" : "ifndef")
                       << '(' << i.var_logic << ')';
        }

        inline std::ostream&
        operator<< (std::ostream& out, conditional::ifmake const& i) {
            return out << (i.is_positive ? "ifmake" : "ifnmake")
                       << '(' << i.var_logic << ')';
        }

        inline std::ostream&
        operator<< (std::ostream& out, conditional::condition const& cond) {
            return out << detail::ppr_variant{cond};
        }

        inline std::ostream&
        operator<< (std::ostream& out, conditional::branch const& br) {
            return out << br.cond() << ' ' << br.contents();
        }

        inline std::ostream&
        operator<< (std::ostream& out, conditional const& cond) {
            out << "Cond { branches = " << detail::ppr_vector{cond.branches()};
            if (auto const& else_ = cond.else_(); else_) {
                out << ", else = " << *else_;
            }
            out << '}';
            return out;
        }

        inline std::ostream&
        operator<< (std::ostream& out, directive const& dir) {
            return out << detail::ppr_variant{dir};
        }

        inline std::ostream&
        operator<< (std::ostream& out, block const& bl) {
            return out << detail::ppr_variant{bl};
        }

        inline std::ostream&
        operator<< (std::ostream& out, makefile const& mk) {
            return out << detail::ppr_vector{mk};
        }
    }
}
