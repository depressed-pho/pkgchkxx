#include <cstdlib>
#include <pkgxx/config.h>
#include <pkgxx/shell_args.hxx>
#include <pkgxx/string_algo.hxx>
#include <sstream>
#include <string_view>
#include <thread>

#include "options.hxx"

namespace fs = std::filesystem;

namespace {
    struct var_def: public std::pair<std::string, std::string> {
        using std::pair<std::string, std::string>::pair;
    };

    std::ostream&
    operator<< (std::ostream& out, var_def const& in) {
        return out << in.first << '=' << in.second;
    }

    std::istringstream&
    operator>> (std::istringstream& in, var_def& out) {
        auto const& str   = in.str();
        auto const  equal = str.find('=');

        if (equal != std::string_view::npos) {
            out.first  = str.substr(0, equal);
            out.second = str.substr(equal + 1);
        }
        else {
            in.setstate(std::ios_base::failbit);
        }
        return in;
    }

    struct excludes: public std::unordered_set<pkgxx::pkgbase> {
        using std::unordered_set<pkgxx::pkgbase>::unordered_set;
    };

    std::ostream&
    operator<< (std::ostream& out, excludes const& in) {
        return pkgxx::join(out, in, ',');
    }

    std::istringstream&
    operator>> (std::istringstream& in, excludes& out) {
        for (auto const& base: pkgxx::words(in.str(), ",")) {
            out.emplace(base);
        }
        return in;
    }
}

namespace pkg_rr {
    options::options(int argc, char* const argv[])
        : verbose{0} {

        _opts.add(optixx::flag{"h"}.store_to(help).help("Print this help"));
        _opts.add(optixx::flag{"B"}.store_to(check_build_version).help("Force exact pkg match - check \"Build version\""));
        _opts.add(optixx::flag{"F"}.store_to(just_fetch).help("Fetch sources (including depends) only, don't build"));
        _opts.add(optixx::option<pkgxx::positive<unsigned>>{"j", "NUM"}
                  .store_to(concurrency)
                  .default_val(std::max(1u, std::thread::hardware_concurrency()))
                  .help("Parallelize certain operations with a given concurrency"));
        _opts.add(optixx::flag{"k"}.store_to(continue_on_errors).help("Keep running, even on error"));
        _opts.add(optixx::flag{"n"}.store_to(dry_run).help("Display actions to be taken but don't actuall run them"));
        _opts.add(optixx::flag{"r"}.store_to(just_replace).help("Just replace, don't create binary packages"));
        _opts.add(optixx::flag{"s"}.store_to(strict).help("Replace even if the ABIs are still compatible (\"strict\")"));
        _opts.add(optixx::flag{"u"}.store_to(check_for_updates).help("Check for mismatched packages and mark them as so"));
        _opts.add(optixx::flag{"v"}
                  .callback([&]() { verbose++; })
                  .help("Be verbose"));
        _opts.add(optixx::option<var_def>{"D", "VARIABLE=VALUE"}
                  .callback([&](auto const& def) {
                      make_vars.insert(def);
                  })
                  .help("Pass given variables and values to make(1)"));
        _opts.add(optixx::option<fs::path>{"L", "PATH"}
                  .store_to(log_dir)
                  .help("Log to path ({PATH}/{pkgdir}/{pkg})"));
        _opts.add(optixx::option<excludes>{"X", "PKGS"}
                  .store_to(no_rebuild)
                  .help("Packages to exclude from being rebuilt"));
        _opts.add(optixx::option<excludes>{"x", "PKGS"}
                  .store_to(no_check)
                  .help("Packages to exclude from mismatch check"));
        _opts.parse(argc, argv);
    }

    void
    options::usage(std::ostream& out) const {
        auto const& progname = _opts.progname();
        auto const& make     = fs::path{CFG_BMAKE}.filename().string();
        out << _opts << std::endl
            << std::endl
            << progname << " does `" << make << " replace' on one package at a time, tsorting the" << std::endl
            << "the packages being replaced according to their interdependencies," << std::endl
            << "which avoids most duplicate rebuilds." << std::endl
            << std::endl
            << progname << " can be used in one of two ways:" << std::endl
            << std::endl
            << "    - `" << make << " replace' is unsafe in that, if the replaced package's ABI" << std::endl
            << "      changes, its dependent packages may break.  If this happens, run" << std::endl
            << "      `" << progname << "' (no arguments) to rebuild them against the" << std::endl
            << "      new version." << std::endl
            << std::endl
            << "    - `pkgchkxx -u' will delete all your mismatched packages (where the" << std::endl
            << "      package version does not match the pkgsrc version), then reinstall" << std::endl
            << "      them one at a time, leaving you without those packages in the" << std::endl
            << "      meantime.  `" << progname << " -u' will instead upgrade them in" << std::endl
            << "      place, allowing you to keep using your system in the meantime" << std::endl
            << "      (maybe...if you're lucky...because " << progname << " replaces" << std::endl
            << "      the \"deepest\" dependency first, things could still break if that" << std::endl
            << "      happens to be a fundamental library whose ABI has changed)." << std::endl;
    }
}
