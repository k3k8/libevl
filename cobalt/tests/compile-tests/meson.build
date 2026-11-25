# SPDX-License-Identifier: MIT

cobalt_cplus_test_programs = [
    'clock',
    'cond',
    'mqueue',
    'mutex',
    'pthread',
    'sched',
    'semaphore',
    'signal',
    'stdio',
    'syslog',
    'timer',
    'timerfd',
]

foreach t : cobalt_cplus_test_programs
    x = executable('cobalt-' + t, t + '.cc',
    cpp_args : [ '-Wno-ignored-qualifiers', '-Wno-missing-field-initializers' ],
    dependencies : libcobalt_dep
)
endforeach

x = executable('cobalt-std-includes', 'std-includes.c',
    dependencies : libcobalt_dep
)

# Make sure we can nullify annotations and compile without libevl support.
x = executable('cobalt-std-includes-libc', 'std-includes.c',
    c_args : [ '-D__EVL(__call)=__call' ],
    dependencies : pthread_dep
)

if build_compat
    subdir('compat')
endif
