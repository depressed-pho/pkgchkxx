#include <cstdlib>
#include <iostream>
#include <optional>
#include <thread>
#include <vector>

#include "options.hxx"

namespace fs = std::filesystem;

namespace pkg_chk {
    options::options(int argc, char* const argv[]) {
        std::optional<pkg_chk::mode> mode_;

        _opts.add(optixx::flag{"a"}
                  .store_to(add_missing)
                  .callback([&]() {
                      mode_ = mode::ADD_DELETE_UPDATE;
                  })
                  .help("Add all missing packages"));
        _opts.add(optixx::flag{"B"}.store_to(check_build_version).help("Force exact pkg match - check \"Build version\" & even downgrade"));
        _opts.add(optixx::flag{"b"}.store_to(use_binary_pkgs).help("Use binary packages"));
        _opts.add(optixx::option<fs::path>{"C", "FILE"}
                  .store_to(pkgchk_conf_path)
                  .help("Use a pkgchk.conf file"));
        _opts.add(optixx::flag{"c"}
                  .callback([&]() {
                      std::cerr << _opts.progname()
                                << ": option -c is deprecated. Use -a -q" << std::endl;
                      mode_          = mode::ADD_DELETE_UPDATE;
                      add_missing    = true;
                      list_ver_diffs = true;
                  }));
        _opts.add(optixx::option<tagset>{"D", "TAGS"}
                  .store_to(add_tags)
                  .help("Comma separated list of additional pkgchk.conf tags to set"));
        _opts.add(optixx::flag{"d"}.store_to(no_clean).help("Do not clean the pkg build directories"));
        _opts.add(optixx::flag{"f"}.store_to(fetch).help("Perform a 'make fetch' for all required packages"));
        _opts.add(optixx::flag{"g"}
                  .callback([&]() {
                      mode_ = mode::GENERATE_PKGCHK_CONF;
                  })
                  .help("Generate an initial pkgchk.conf file"));
        _opts.add(optixx::flag{"h"}
                  .callback([&]() {
                      mode_ = mode::HELP;
                  })
                  .help("Print this help"));
        _opts.add(optixx::flag{"i"}
                  .callback([&]() {
                      std::cerr << _opts.progname()
                                << ": option -i is deprecated. Use -u -q" << std::endl;
                      mode_          = mode::ADD_DELETE_UPDATE;
                      update         = true;
                      list_ver_diffs = true;
                  }));
        _opts.add(optixx::option<pkgxx::positive<unsigned>>{"j", "NUM"}
                  .store_to(concurrency)
                  .default_val(std::max(1u, std::thread::hardware_concurrency()))
                  .help("Parallelize certain operations with a given concurrency"));
        _opts.add(optixx::flag{"k"}.store_to(continue_on_errors).help("Continue with further packages if errors are encountered"));
        _opts.add(optixx::option<fs::path>{"L", "FILE"}
                  .callback([&](auto const& path) {
                      logfile.open(path, std::ios_base::app);
                      if (!logfile) {
                          using namespace std::literals;
                          throw std::system_error{
                              errno, std::generic_category(), "Failed to open: "s + path.string()};
                      }
                      logfile.exceptions(std::ios_base::badbit);
                  })
                  .help("Redirect output from commands run into file"));
        _opts.add(optixx::flag{"l"}
                  .callback([&]() {
                      mode_ = mode::LIST_BIN_PKGS;
                  })
                  .help("List binary packages including dependencies"));
        _opts.add(optixx::flag{"N"}
                  .callback([&]() {
                      mode_ = mode::LOOKUP_TODO;
                  })
                  .help("List installed packages for which a newer version is in TODO"));
        _opts.add(optixx::flag{"n"}.store_to(dry_run).help("Display actions that would be taken, but do not perform them"));
        _opts.add(optixx::option{"P", "DIR"}
                  .store_to(bin_pkg_path)
                  .help("Set PACKAGES dir (overrides any other setting)"));
        _opts.add(optixx::flag{"p"}.store_to(print_pkgpaths_to_check).help("Display the list of pkgpaths that match the current tags"));
        _opts.add(optixx::flag{"q"}.store_to(list_ver_diffs).help("Do not display actions or take any action; only list packages"));
        _opts.add(optixx::flag{"r"}
                  .store_to(delete_mismatched)
                  .callback([&]() {
                      mode_ = mode::ADD_DELETE_UPDATE;
                  })
                  .help("Recursively remove mismatches (use with care)"));
        _opts.add(optixx::flag{"s"}.store_to(build_from_source).help("Use source for building packages"));
        _opts.add(optixx::option<tagset>{"U", "TAGS"}
                  .store_to(remove_tags)
                  .help("Comma separated list of pkgchk.conf tags to unset ('*' for all)"));
        _opts.add(optixx::flag{"u"}
                  .store_to(update)
                  .callback([&]() {
                      mode_ = mode::ADD_DELETE_UPDATE;
                  })
                  .help("Update all mismatched packages"));
        _opts.add(optixx::flag{"v"}.store_to(verbose).help("Be verbose"));
        _opts.parse(argc, argv);

        if (mode_) {
            mode = *mode_;
        }
        else {
            throw std::runtime_error{"must specify at least one of -a, -g, -l, -r, -u, or -N"};
        }

        if (fetch && !build_from_source) {
            throw std::runtime_error{
                "-f is an option to pre-fetch source distributions to build packages,"
                " which does not make sense if one doesn't intend to build them"};
        }

        if (!use_binary_pkgs && !build_from_source) {
            use_binary_pkgs   = true;
            build_from_source = true;
        }
    }

    void
    options::usage(std::ostream& out) const {
        auto const& progname = _opts.progname();
        out << _opts << std::endl
            << std::endl
            << "pkgchkxx verifies installed packages against pkgsrc." << std::endl
            << "The most common usage is '" << progname << " -u -q' to check all installed packages or" << std::endl
            << '\'' << progname << " -u' to update all out of date packages." << std::endl
            << "For more advanced usage, including defining a set of desired packages based" << std::endl
            << "on hostname and type, see " << progname << "(8)." << std::endl
            << std::endl
            << "If neither -b nor -s is given, both are assumed with -b preferred." << std::endl;
    }
}
