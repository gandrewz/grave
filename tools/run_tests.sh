#!/bin/bash
# Runs every proof group. CPU timing runs alone at the end so the other groups cannot disturb it.
cli=$1; tmp=$(mktemp -d); rc=0
for g in null alias match pad clicks misc; do ( "$cli" test $g > $tmp/$g; echo $? > $tmp/$g.rc ) & done; wait
"$cli" test cpu > $tmp/cpu; echo $? > $tmp/cpu.rc
for g in null alias match pad clicks misc cpu; do grep -E "PASS|FAIL  |seg" $tmp/$g; [ "$(cat $tmp/$g.rc)" = 0 ] || rc=1; done
[ $rc = 0 ] && echo "ALL GROUPS PASSED" || echo "SOMETHING FAILED"; rm -r "$tmp"; exit $rc
