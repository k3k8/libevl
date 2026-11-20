# SPDX-License-Identifier: MIT

cobalt_compat_test_programs = [
    'ex',
    'io',
    'select',
    'setmode',
]

foreach t : cobalt_compat_test_programs
    x = executable('cobalt-compat-' + t, t + '.c',
    include_directories : [ include_directories('../../../evl/tests') ],
    install : true,
    install_dir : evl_cmddir + '/tests',
    dependencies : [ libtest_dep, libcobalt_dep ]
)
endforeach
