libcobalt_sources = [
    'attr.c',
    'clock.c',
    'cond.c',
    'internal.c',
    'mqueue.c',
    'mutex.c',
    'pthread.c',
    'sched.c',
    'semaphore.c',
    'signal.c',
    'stdio.c',
    'syslog.c',
    'timer.c',
    'timerfd.c',
]

if build_compat
    libcobalt_sources += [
        'compat/io.c',
        'compat/pthread.c',
        'compat/sched.c',
        'compat/select.c',
        'compat/sys.c',
    ]
endif

libcobalt = both_libraries('cobalt', libcobalt_sources,
     include_directories : [ libcobalt_incdirs ],
     install : true,
     version : libcobalt_dso_version,
     dependencies : [ libevl_dep ],
)

libcobalt_dep = declare_dependency(link_with : libcobalt,
     include_directories : [ libcobalt_shadow_incdirs, libcobalt_incdirs ],
     dependencies : [ libevl_dep ],
)

pkg.generate(libcobalt,
     description : 'POSIX interface library for EVL',
     requires : libevl,
     subdirs : [ 'cobalt/shadow', '.' ],
     extra_cflags : [ '-D_GNU_SOURCE' ],
)
