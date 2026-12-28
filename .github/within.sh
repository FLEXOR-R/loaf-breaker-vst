#!/usr/bin/env bash
# within SECONDS CMD ARGS..: the command, and its own result. Still running after that long (28 Dec 2026: a check hung on the Mac for 20 minutes without a word, and
# GitHub waits six hours): where each of its threads stands (`sample`, a Mac's own), then it is stopped and the step fails.
s=$1; shift
"$@" & p=$!
for ((i = 0; i < s; i++)); do kill -0 $p 2> /dev/null || { wait $p; exit $?; }; sleep 1; done
echo "::error::still running after $s s: $*"
if command -v sample > /dev/null; then
    sample $p 2 -mayDie -file hung.txt > /dev/null 2>&1
    sed -n '/^Call graph/,/^Total number/p' hung.txt | cut -c1-220 | head -300
fi
kill -9 $p 2> /dev/null
exit 124
