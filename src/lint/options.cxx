#include <cstdlib>
#include <iostream>
#include <pkgxx/shell_args.hxx>
#include <pkgxx/xdg_basedir.hxx>
#include <thread>

#include "options.hxx"

namespace fs = std::filesystem;

namespace lint {
    options::options(int argc, char* const argv[]) {
        auto const default_database_file =
            pkgxx::XDG_STATE_HOME() / "lintpkgxx.db";

        auto const is_non_empty = [](std::filesystem::path const& path) {
            return !path.empty();
        };

        auto& gen = _opts.add(optixx::group{"General options"});
        gen.add(optixx::flag{"h"}.store_to(help).help("Print this help. See lintpkgxx(1) for more information"));
        gen.add(optixx::option<pkgxx::positive<unsigned>>{"j", "NUM"}
                .store_to(concurrency)
                .default_val(std::max(1u, std::thread::hardware_concurrency()))
                .help("Parallelize certain operations with a given concurrency"));
        gen.add(optixx::flag{"v"}.store_to(verbose).help("Be verbose"));

        auto& mak = _opts.add(optixx::group{"Makefile options"});
        mak.add(optixx::flag{"B"}.store_to(list_broken).help("List packages marked as 'BROKEN'"));

        auto& misc = _opts.add(optixx::group{"Miscellanious"});
        misc.add(optixx::option<std::filesystem::path>{"E", "FILE"}
                 .store_to(export_db)
                 .implicit_val(default_database_file)
                 .validate(is_non_empty)
                 .help("Export the internal pkgsrc database to file"));
        misc.add(optixx::flag{"xml"}
                 .hidden()
                 .help("Export database as XML"));
        misc.add(optixx::option<std::filesystem::path>{"I", "FILE"}
                 .store_to(import_db)
                 .implicit_val(default_database_file)
                 .validate(is_non_empty)
                 .help("Import the internal pkgsrc database from file"));

        auto& mods = _opts.add(optixx::group{"Modifiers"});
        mods.add(optixx::option<std::filesystem::path>{"P", "DIR"}
                 .store_to(PKGSRCDIR)
                 .validate(is_non_empty)
                 .help("Set PKGSRCDIR"));
        auto& D = mods.add(optixx::flag{"D"}
                           .hidden()
                           .help("Debug makefile and glob parsing"));
        mods.add(optixx::flag{"L"}.store_to(list_makefiles).help("List each Makefile when scanned"));

        auto& makefiles = _opts.add(optixx::positional<std::vector<std::string>>{});
        _opts.parse(argc, argv);

        // -D is unsupported and ignored, but it takes any number of
        // arguments. Only allow positional arguments in this case.
        if (auto const& args = makefiles.value(); !args.empty() && !D) {
            throw std::runtime_error{
                "Unknown arguments: " + pkgxx::shell_args(args).string()};
        }
    }
}
