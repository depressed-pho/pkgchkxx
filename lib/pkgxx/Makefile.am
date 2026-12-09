noinst_LTLIBRARIES = libpkgxx.la

libpkgxx_la_SOURCES = \
	always_false_v.hxx \
	build_version.hxx build_version.cxx \
	bzip2stream.cxx bzip2stream.hxx \
	environment.cxx environment.hxx \
	fdstream.hxx fdstream.cxx \
	graph.hxx \
	gzipstream.cxx gzipstream.hxx \
	harness.hxx harness.cxx \
	hash.hxx \
	iterable.hxx \
	makevars.hxx \
	mutex_guard.hxx \
	numeral.hxx \
	nursery.cxx nursery.hxx \
	ordered.hxx \
	permissive_shared_ptr.hxx \
	pkgdb.cxx pkgdb.hxx \
	pkgname.cxx pkgname.hxx \
	pkgpath.cxx pkgpath.hxx \
	pkgpattern.cxx pkgpattern.hxx \
	process.hxx \
	progress_bar.cxx progress_bar.hxx \
	rusage.hxx \
	shell_args.hxx shell_args.cxx \
	tap.hxx tap.cxx \
	signal.hxx signal.cxx \
	spawn.cxx spawn.hxx \
	stream.hxx \
	string_algo.hxx \
	summary.hxx summary.cxx \
	tempfile.cxx tempfile.hxx \
	todo.cxx todo.hxx \
	tty.cxx tty.hxx \
	unwrap.hxx \
	value_or_ref.hxx \
	varcache.hxx varcache.cxx \
	wwwstream.cxx wwwstream.hxx \
	xargs_fold.hxx \
	xdg_basedir.cxx xdg_basedir.hxx

libpkgxx_la_CXXFLAGS = \
	-I$(top_builddir)/lib \
	-I$(top_srcdir)/lib \
	-DCFG_PREFIX='"$(prefix)"' \
	$(BZIP2_CPPFLAGS) \
	$(LIBFETCH_CFLAGS) \
	$(ZLIB_CPPFLAGS)

libpkgxx_la_LDFLAGS = \
	$(BZIP2_LIBS) \
	$(LIBFETCH_LIBS) \
	$(ZLIB_LIBS)
