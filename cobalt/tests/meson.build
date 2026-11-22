# SPDX-License-Identifier: MIT

cobalt_test_programs = [
    'clock-read',
    'clock-sleep',
    'clock-sleep-errors',
    'clockwait',
    'cond-broadcast',
    'cond-notify-inband',
    'cond-signal',
    'cond-timedwait',
    'mq-basic',
    'mq-fork',
    'mq-notify',
    'mq-timed',
    'mq-wakeup',
    'mutex-basic',
    'mutex-pi',
    'mutex-pp',
    'mutex-recursive',
    'mutex-timedlock',
    'pthread-create',
    'pthread-eattr',
    'pthread-schedparam',
    'pthread-unattached',
    'sched-policy',
    'sched-yield',
    'sem-destroy-busy',
    'sem-timedwait',
    'sem-trywait',
    'sem-wait',
    'signal-errors',
    'signal-group',
    'signal-pending',
    'signal-timedwait',
    'signal-wait',
    'stdio-fclose',
    'stdio-stdout',
    'syslog-relay',
    'timerfd-oneshot',
    'timerfd-periodic',
    'timer-oneshot',
    'timer-overrun',
    'timer-periodic',
]

foreach t : cobalt_test_programs
    x = executable('cobalt-' + t, t + '.c',
    include_directories : [ include_directories('../../evl/tests') ],
    install : true,
    install_dir : evl_cmddir + '/tests',
    dependencies : [ libtest_dep, libcobalt_dep ]
)
endforeach

if build_compat
    subdir('compat')
endif

subdir('compile-tests')
