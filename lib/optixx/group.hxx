#pragma once

#include <cstddef>
#include <memory>
#include <optixx/option.hxx>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <vector>

namespace optixx {
    struct group_base {
    protected:
        group_base() = default;

    public:
        group_base(group_base const&) = default;
        group_base(group_base&&) = default;

        /** Register an option and return a reference to it. */
        template <typename Opt,
                  typename = std::enable_if_t<
                                 std::is_rvalue_reference_v<Opt&&> &&
                                 std::is_base_of_v<option_base, Opt>>>
        Opt&
        add(Opt&& opt);

#if !defined(DOXYGEN)
        using const_iterator =
            std::vector<
                std::shared_ptr<option_base>>::const_iterator;

        const_iterator
        begin() const noexcept {
            return _options.begin();
        }

        const_iterator
        end() const noexcept {
            return _options.end();
        }
#endif

    private:
        std::vector<
            std::shared_ptr<option_base>> _options;
    };

    /** A group of options. Useful if you want to split the help message
     * into several groups.
     */
    struct group final: public group_base {
        /** Construct a group with the given title, which must be
         * non-empty. It should not have a trailing colon.
         */
        template <std::size_t N>
        group(char const (&title)[N]);

#if !defined(DOXYGEN)
        std::string_view const&
        title() const noexcept {
            return _title;
        }
#endif

    private:
        std::string_view _title;
    };

    // Implementation

    template <typename Opt, typename>
    Opt&
    group_base::add(Opt&& opt) {
        auto const& ptr =
            _options.emplace_back(
                std::make_shared<Opt>(std::move(opt)));
        return static_cast<Opt&>(*ptr);
    }

    template <std::size_t N>
    group::group(char const (&title)[N])
        : _title{title} {

        static_assert(N > 0, "Group title must be non-empty");
    }
}
