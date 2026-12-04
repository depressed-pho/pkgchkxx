#pragma once

#include <algorithm>
#include <deque>
#include <filesystem>
#include <optixx/group.hxx>
#include <optixx/positional.hxx>
#include <optixx/terminal.hxx>
#include <ostream>
#include <sstream>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <unordered_map>
#include <vector>

namespace optixx {
    struct options: public group_base {
        /** Register an option or a positional argument and return a
         * reference to it.
         */
        template <typename Opt,
                  typename = std::enable_if_t<
                                 std::is_rvalue_reference_v<Opt&&> &&
                                 (std::is_base_of_v<option_base    , Opt> ||
                                  std::is_base_of_v<positional_base, Opt>)>>
        Opt&
        add(Opt&& opt);

        /** Register a group of options and return a reference to it. */
        group&
        add(group&& grp);

        void
        parse(int argc, char const* const argv[]);

        /** Return the name of program. This can be called only after
         * calling parse(), otherwise it raises a \c std::logic_error.
         */
        std::string const&
        progname() const;

        friend std::ostream&
        operator<< (std::ostream& out, options const& opts);

    private:
        using optmap_type =
            std::tuple<
                // Short options
                std::unordered_map<
                    char,
                    std::shared_ptr<option_base>
                    >,
                // Long options
                std::unordered_map<
                    std::string_view,
                    std::shared_ptr<option_base>
                    >
                >;

        optmap_type const&
        build_optmap();

        std::vector<group>                    _groups;
        std::vector<
            std::shared_ptr<positional_base>> _positionals;
        std::optional<optmap_type>            _optmap;
        std::optional<std::string>            _progname;
    };

    // Implementation

    template <typename Opt, typename>
    Opt&
    options::add(Opt&& opt) {
        if (_optmap) {
            throw std::logic_error{
                "No options can be added after calling parse()"};
        }
        if constexpr (std::is_base_of_v<option_base, Opt>) {
            return group_base::add(std::forward<Opt>(opt));
        }
        else {
            for (auto const& positional: _positionals) {
                if (positional->is_multi()) {
                    throw std::logic_error{
                        "The last positional argument takes all the remaining ones"};
                }
            }
            auto const& ptr =
                _positionals.emplace_back(
                    std::make_shared<Opt>(std::move(opt)));
            return static_cast<Opt&>(*ptr);
        }
    }

    inline group&
    options::add(group&& grp) {
        if (_optmap) {
            throw std::logic_error{
                "No groups can be added after calling parse()"};
        }
        return _groups.emplace_back(std::move(grp));
    }

    inline void
    options::parse(int argc, char const* const argv[]) {
        _progname = std::filesystem::path{argv[0]}.filename().string();
        auto const& [short_opts, long_opts] = build_optmap();

        std::deque<std::pair<std::size_t, std::string_view>> non_opts;
        for (int i = 1; i < argc; i++) {
            std::string_view arg = argv[i];
            if (arg == "--") {
                // Everything is non-option argument after this.
                for (int j = i+1; j < argc; j++) {
                    non_opts.push_back(
                        std::make_pair(
                            static_cast<std::size_t>(j), arg));
                }
            }
            else if (arg.substr(0, 2) == "--") {
                // A long option. This is easy to parse.
                std::string_view opt = arg.substr(2);
                std::optional<std::string_view> optarg;
                if (auto const equal = opt.find('='); equal != std::string_view::npos) {
                    optarg = opt.substr(equal + 1);
                    opt    = opt.substr(0, equal);
                }

                if (auto it = long_opts.find(opt); it != long_opts.end()) {
                    auto const& option = it->second;
                    // We don't know if this option takes an argument. If
                    // there is an equal sign, it's definitely an argument
                    // so we can just pass it. Otherwise, peek the next
                    // token from argv and if it doesn't look like an
                    // option try passing it to the option.
                    if (optarg) {
                        // optarg is "bar" in "--foo=bar".
                        if (!option->parse(opt, optarg)) {
                            // But it didn't consume it.
                            throw std::runtime_error{
                                "Option --" + std::string{opt} + " doesn't take arguments"};
                        }
                    }
                    else {
                        // What about the next argument if there is any?
                        if (i + 1 < argc) {
                            std::string_view next_arg = argv[i+1];
                            if (next_arg.substr(0, 1) == "-") {
                                // This looks like an option, which means
                                // there's no argument given.
                                option->parse(opt, std::nullopt);
                            }
                            else {
                                // This could be an argument, like "bar" in
                                // {"--foo", bar"}.
                                if (option->parse(opt, next_arg)) {
                                    // And it was indeed an option argument.
                                    i++;
                                }
                            }
                        }
                        else {
                            // No more arguments in argv.
                            option->parse(opt, std::nullopt);
                        }
                    }
                }
                else {
                    throw std::runtime_error{"Unknown option: " + std::string{arg}};
                }
            }
            else if (arg.length() > 1 && arg.substr(0, 1) == "-") {
                // A short option. Harder than long ones...
                std::string_view opt = arg.substr(1);
                for (std::string_view::size_type j = 0; j < opt.length(); j++) {
                    char const a = opt[j];
                    if (auto it = short_opts.find(a); it != short_opts.end()) {
                        auto const& option = it->second;
                        // We don't know if this option takes an
                        // argument. If another short option is following
                        // this argument, e.g. "-ab" where "-b" is a valid
                        // option, then there's no option argument for
                        // "-a".
                        if (opt.length() > j + 1) {
                            char const b = opt[j+1];
                            if (short_opts.find(b) == short_opts.end()) {
                                // "-b" isn't a valid option, which means
                                // this "b" is an option argument for "-a".
                                if (!option->parse(a, opt.substr(j+1))) {
                                    // But it didn't consume it.
                                    throw std::runtime_error{
                                        "Unknown option: -" + std::string{1, b}};
                                }
                                break;
                            }
                            else {
                                // "-b" is a valid option, which means
                                // there's no argument for "-a".
                                option->parse(a, std::nullopt);
                            }
                        }
                        else {
                            // What about the next argument if there is
                            // any?
                            if (i + 1 < argc) {
                                std::string_view next_arg = argv[i+1];
                                if (next_arg.substr(0, 1) == "-") {
                                    // This looks like an option, which
                                    // means there's no argument given.
                                    option->parse(a, std::nullopt);
                                }
                                else {
                                    // This could be an argument, like "foo" in
                                    // {"-a", "foo"}.
                                    if (option->parse(a, next_arg)) {
                                        // And it was indeed an option
                                        // argument.
                                        i++;
                                    }
                                }
                            }
                            else {
                                // No more arguments in argv.
                                option->parse(a, std::nullopt);
                            }
                        }
                    }
                    else {
                        throw std::runtime_error{
                            "Unknown option: -" + std::string{1, a}};
                    }
                }
            }
            else {
                non_opts.push_back(
                    std::make_pair(
                        static_cast<std::size_t>(i), arg));
            }
        }

        for (auto& positional: _positionals) {
            if (positional->is_multi()) {
                for (auto const& [pos, arg]: non_opts) {
                    positional->parse(pos, arg);
                }
                non_opts.clear();
                break;
            }
            else {
                if (non_opts.empty()) {
                    break;
                }
                else {
                    auto const& [pos, arg] = non_opts.front();
                    positional->parse(pos, arg);
                    non_opts.pop_front();
                }
            }
        }
        if (!non_opts.empty()) {
            auto const& [pos, arg] = non_opts.front();
            std::ostringstream out;
            out << "Unknown argument at position "
                << pos << ": " << arg;
            throw std::invalid_argument{out.str()};
        }

        for (auto const& option: *this) {
            option->done();
        }
        for (auto const& group: _groups) {
            for (auto const& option: group) {
                option->done();
            }
        }
        for (auto const& positional: _positionals) {
            positional->done();
        }
    }

    inline std::string const&
    options::progname() const {
        if (_progname) {
            return *_progname;
        }
        else {
            throw std::logic_error{"progname() can only be called after calling parse()"};
        }
    }

    inline options::optmap_type const&
    options::build_optmap() {
        if (!_optmap) {
            _optmap.emplace();
            auto const populate = [&](auto const& option) {
                for (auto const& name: option->short_names()) {
                    auto const& [_it, emplaced] = std::get<0>(*_optmap).emplace(name, option);
                    if (!emplaced) {
                        std::ostringstream out;
                        out << "Conflicting definitions of option -" << name;
                        throw std::invalid_argument{out.str()};
                    }
                }
                for (auto const& name: option->long_names()) {
                    auto const& [_it, emplaced] = std::get<1>(*_optmap).emplace(name, option);
                    if (!emplaced) {
                        std::ostringstream out;
                        out << "Conflicting definitions of option --" << name;
                        throw std::invalid_argument{out.str()};
                    }
                }
            };
            for (auto const& option: *this) {
                populate(option);
            }
            for (auto const& group: _groups) {
                for (auto const& option: group) {
                    populate(option);
                }
            }
        }
        return *_optmap;
    }

    inline std::ostream&
    operator<< (std::ostream& out, options const& opts) {
        if (auto const& progname = opts._progname; progname) {
            // We need a terminal size, but we don't know if "out" is
            // connected to a tty. There is even a possibility where "out"
            // isn't backed by a real file handle. So the only way to
            // obtain the size is to open /dev/tty and call TIOCGWINSZ on
            // it. There is going to be a standardised function
            // tcgetwinsize(3) but it's not portable at the moment.
            std::size_t const term_width   = term_size().width;
            std::size_t const padding      = 2;
            std::size_t const spacing      = 2;
            std::size_t const max_left_col = term_width / 3 - padding - spacing / 2;
            // Print the header.
            {
                std::string header = "Usage: " + *progname;
                std::size_t const indent = header.length() + 1;
                header += " [OPTIONS...]";
                bool is_first = true;
                for (auto const& positional: opts._positionals) {
                    if (auto const& rendered = positional->render(); rendered) {
                        if (is_first || header.length() + 1 + rendered->length() <= term_width) {
                            // This argument fits the line.
                            header  += ' ';
                            header  += *rendered;
                            is_first = false;
                        }
                        else {
                            // It doesn't fit. Flush the buffered line.
                            out << header << std::endl;
                            header   = detail::spaces(indent).str() + *rendered;
                            is_first = true;
                        }
                    }
                }
                out << header;
            }
            // First pass: scan all groups and decide the width of the
            // left-side column.
            std::size_t left_column_width;
            {
                std::size_t max_width = 0;
                for (auto const& option: opts) {
                    if (!option->hidden()) {
                        for (auto const& line: option->render_names(term_width)) {
                            max_width = std::max(max_width, line.length());
                        }
                    }
                }
                for (auto const& group: opts._groups) {
                    for (auto const& option: group) {
                        if (!option->hidden()) {
                            for (auto const& line: option->render_names(term_width)) {
                                max_width = std::max(max_width, line.length());
                            }
                        }
                    }
                }
                left_column_width = std::min(max_left_col, max_width);
            }
            // Second pass: For each option, if its names fit the width of
            // the left-side column, print them along with its help on the
            // same line. Otherwise print names on separate lines.
            {
                auto const render_option = [&](auto const& option) {
                    auto const help_indent = padding + left_column_width + spacing;
                    auto const names = option->render_names(term_width);
                    if (names.size() == 1 && names[0].length() <= left_column_width) {
                        out << std::endl
                            << detail::spaces(padding)
                            << detail::pad(left_column_width, names[0])
                            << detail::spaces(spacing);
                    }
                    else {
                        for (auto const& line: names) {
                            out << std::endl
                                << detail::spaces(padding)
                                << line;
                        }
                        out << std::endl
                            << detail::spaces(help_indent);
                    }

                    bool is_first = true;
                    auto column = help_indent;
                    for (auto const& word: detail::words(option->render_help())) {
                        if (is_first || column + 1 + word.length() + padding <= term_width) {
                            // This word fits the line.
                            if (is_first) {
                                is_first = false;
                            }
                            else {
                                out << ' ';
                                column++;
                            }
                            out << word;
                            column += word.length();
                        }
                        else {
                            // It doesn't fit.
                            out << std::endl
                                << detail::spaces(help_indent)
                                << word;
                            column = help_indent + word.length();
                        }
                    }
                };
                bool is_first = true;
                for (auto const& option: opts) {
                    if (!option->hidden()) {
                        if (is_first) {
                            out << std::endl;
                            is_first = false;
                        }
                        render_option(option);
                    }
                }
                for (auto const& group: opts._groups) {
                    out << std::endl << std::endl << group.title() << ':';
                    for (auto const& option: group) {
                        if (!option->hidden()) {
                            render_option(option);
                        }
                    }
                }
            }
            return out;
        }
        else {
            throw std::logic_error{"Help message cannot be printed until options are parsed"};
        }
    }
}
