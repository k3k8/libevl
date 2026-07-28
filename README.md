
What's this?
------------

See https://v4.xenomai.org/overview/

How to build?
-------------

See https://v4.xenomai.org/core/build-steps/

How to test?
------------

Once libevl is installed on the target, run `evl-test` to execute all
tests, or `evl-test -l` to list them.

Changes are exercised on real hardware and QEMU instances by the
Xenomai LAVA lab at https://lava.xenomai.org/. The images the lab
boots are built with kas from a Yocto layer carrying the EVL kernel,
libevl and the test suite, so that the same image can be rebuilt
locally for testing on a QEMU/KVM guest.
