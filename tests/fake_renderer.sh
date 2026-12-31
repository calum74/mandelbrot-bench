#!/bin/sh
# Usage: fake_renderer.sh milliseconds output
# Takes 0.1s to start, and then a known amount of time to render
sleep 0.1
sleep "$(printf '%d.%03d' $(($1 / 1000)) $(($1 % 1000)))"
echo image > "$2"
echo done
