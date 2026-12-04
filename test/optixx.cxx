#include <optixx/optixx.hxx>
#include <pkgxx/tap.hxx>

static void
test_flags(pkgxx::tap& tap) {
    bool short_flag;
    bool long_flag;

    optixx::options opts;
    opts.add(optixx::flag{"s"   }.store_to(short_flag).help("Short flag"));
    opts.add(optixx::flag{"long"}.store_to(long_flag).help("Long flag"));

    char const* const argv[] = {"prog", "-s", "--long"};
    opts.parse(3, argv);

    tap.is(short_flag, true, "-s");
    tap.is(long_flag , true, "--long");
}

static void
test_long_option(pkgxx::tap& tap) {
    int num;

    optixx::options opts;
    auto& opt_num = opts.add(optixx::option<int>{"num"}.store_to(num));

    char const* const argv[] = {"prog", "--num=42"};
    opts.parse(2, argv);

    tap.is(num, 42, "--num=42");
    tap.is(opt_num.value(), 42, "opt_num.value() returns 42");
}

static void
test_short_option_packed(pkgxx::tap& tap) {
    bool flag;
    int num;

    optixx::options opts;
    opts.add(optixx::flag{"f"}.store_to(flag));
    opts.add(optixx::option<int>{"n"}.store_to(num));

    char const* const argv[] = {"prog", "-fn42"};
    opts.parse(2, argv);

    tap.is(flag, true, "packed -f");
    tap.is(num, 42, "packed -n");
}

static void
test_short_option_separated(pkgxx::tap& tap) {
    bool flag;
    int num;

    optixx::options opts;
    opts.add(optixx::flag{"f"}.store_to(flag));
    opts.add(optixx::option<int>{"n"}.store_to(num));

    char const* const argv[] = {"prog", "-n", "42"};
    opts.parse(3, argv);

    tap.is(num, 42, "separated -n");
}

static void
test_optional_omitted(pkgxx::tap& tap) {
    std::optional<std::string> s;

    optixx::options opts;
    opts.add(optixx::option<std::string>{"s"}.store_to(s));

    char const* const argv[] = {"prog"};
    opts.parse(1, argv);

    tap.is_deeply(s, decltype(s){}, "omitted -s");
}

static void
test_implicit_omitted(pkgxx::tap& tap) {
    bool flag;
    int num;

    optixx::options opts;
    opts.add(optixx::flag{"f"}.store_to(flag));
    opts.add(optixx::option<int>{"n"}.store_to(num).implicit_val(42));

    char const* const argv[] = {"prog", "-nf"};
    opts.parse(2, argv);

    tap.is(flag, true, "flag");
    tap.is(num, 42, "implicit -n");
}

static void
test_implicit_specified(pkgxx::tap& tap) {
    int num;

    optixx::options opts;
    opts.add(optixx::option<int>{"n"}.store_to(num).implicit_val(42));

    char const* const argv[] = {"prog", "-n123"};
    opts.parse(2, argv);

    tap.is(num, 123, "explicit -n");
}

static void
test_default_omitted(pkgxx::tap& tap) {
    int num;

    optixx::options opts;
    opts.add(optixx::option<int>{"n"}.store_to(num).default_val(42));

    char const* const argv[] = {"prog"};
    opts.parse(1, argv);

    tap.is(num, 42, "default -n");
}

static void
test_default_specified(pkgxx::tap& tap) {
    int num;

    optixx::options opts;
    opts.add(optixx::option<int>{"n"}.store_to(num).default_val(42));

    char const* const argv[] = {"prog", "-n", "123"};
    opts.parse(3, argv);

    tap.is(num, 123, "overriding default -n");
}

static void
test_multi_option(pkgxx::tap& tap) {
    std::vector<int> vec;

    optixx::options opts;
    opts.add(optixx::option<std::vector<int>>{"n"}.store_to(vec));

    char const* const argv[] = {"prog", "-n1", "-n2", "-n3"};
    opts.parse(4, argv);

    tap.is_deeply(vec, std::vector{1, 2, 3}, "multi -n");
}

static void
test_positional(pkgxx::tap& tap) {
    int a;
    int b;
    std::vector<int> c;

    optixx::options opts;
    opts.add(optixx::positional<int>{}.store_to(a));
    opts.add(optixx::positional<int>{}.store_to(b));
    opts.add(optixx::positional<std::vector<int>>{}.store_to(c));

    char const* const argv[] = {"prog", "1", "2", "3", "4", "5"};
    opts.parse(6, argv);

    tap.is(a, 1, "positional a");
    tap.is(b, 2, "positional b");
    tap.is_deeply(c, std::vector{3, 4, 5}, "positional c");
}

static void
test_callbacks(pkgxx::tap& tap) {
    int n = 0;
    int v = 1;
    int x = 0;
    int y = 0;

    optixx::options opts;
    opts.add(optixx::flag{"n"}
             .callback([&]() { n++; }));
    opts.add(optixx::option<std::vector<int>>{"v"}
             .callback([&](int val) {
                 v *= val;
             }));
    opts.add(optixx::positional<int>{}
             .callback([&](int val) {
                 x = val;
             }));
    opts.add(optixx::positional<std::vector<int>>{}
             .callback([&](int val) {
                 y += val;
             }));

    char const* const argv[] = {"prog", "-nnn", "-v2", "-v3", "42", "11", "22"};
    opts.parse(7, argv);

    tap.is(n,  3, "callback -n");
    tap.is(v,  6, "callback -v");
    tap.is(x, 42, "callback x");
    tap.is(y, 33, "callback y");
}

int main() {
    return pkgxx::tap{}.run([](auto& tap) {
        test_flags(tap);
        test_long_option(tap);
        test_short_option_packed(tap);
        test_short_option_separated(tap);
        test_optional_omitted(tap);
        test_implicit_omitted(tap);
        test_implicit_specified(tap);
        test_default_omitted(tap);
        test_default_specified(tap);
        test_multi_option(tap);
        test_positional(tap);
        test_callbacks(tap);
    });
}
