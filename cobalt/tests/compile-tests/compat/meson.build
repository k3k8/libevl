# SPDX-License-Identifier: MIT

cobalt_compat_cplus_test_programs = [
    'io',
    'pthread',
    'sched',
    'select',
    'sys',
]

foreach t : cobalt_compat_cplus_test_programs
    x = executable('cobalt-compat-' + t, t + '.cc',
    cpp_args : [ '-Wno-ignored-qualifiers', '-Wno-missing-field-initializers' ],
    dependencies : libcobalt_dep
)
endforeach
