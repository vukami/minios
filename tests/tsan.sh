#!/bin/sh
# Run by "make tsan" after a ThreadSanitizer build. Runs every thread command in
# its safe modes; TSan makes the program exit with status 66 on any data race.
# (sync race --unsafe is left out on purpose: it is a data race by design.)
export TSAN_OPTIONS="halt_on_error=1 exitcode=66"
RUN="setarch $(uname -m) -R ./minios"
fail=0
check() {
    if $RUN "$@" > /dev/null 2> /tmp/minios-tsan.log; then
        echo "TSAN CLEAN  $*"
    else
        echo "TSAN FAIL   $*"
        head -30 /tmp/minios-tsan.log
        fail=1
    fi
}
check sync race -t 8 -n 100000
check sync pc -p 3 -c 2 -b 4 -n 200 --seed 7
check sync philo -n 5 -m 20 --strategy ordered --seed 3
check sync philo -n 5 -m 20 --strategy waiter --seed 3
check sync barber -c 3 -n 100 --seed 5
[ "$fail" -eq 0 ] && echo "make tsan: no data races"
exit $fail
