# SPDX-License-Identifier: MIT

executable('evl',
    'evl.c',
    c_args: [ '-DCMDDIR="' + evl_cmddir + '"' ],
    install: true,
    dependencies: libevl_dep
)

executable('evl-ps',
    'evl-ps.c',
    include_directories : libevl_incdirs,
    install: true,
    install_dir : evl_cmddir,
)

executable('evl-check',
    'evl-check.c',
    install: true,
    install_dir : evl_cmddir,
)

libbpf_dep = dependency('libbpf')

executable('evl-net',
    'evl-net.c',
    install: true,
    install_dir : evl_cmddir,
    dependencies: [ libevl_dep, libbpf_dep ]
)

helper_scripts = [
	'evl-gdb',
	'evl-help',
	'evl-start',
	'evl-stop',
	'evl-test',
	'evl-trace',
	'trace.evl',
	'trace.irq',
	'trace.timer',
	'kconf-checklist.evl',
]

install_data(helper_scripts,
	install_dir : evl_cmddir,
	install_mode : 'r-xr-x---'
)
