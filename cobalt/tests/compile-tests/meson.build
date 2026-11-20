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

if build_compat
    subdir('compat')
endif
