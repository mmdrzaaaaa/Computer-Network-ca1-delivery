#!/bin/bash
# Helper script to run any of the binaries
PROG="$1"
shift

if [ -z "$PROG" ]; then
    echo "Usage: ./run.sh <ping-server|ping-client|chat-server|chat-client|ftp-server|ftp-client> [arguments...]"
    exit 1
fi

if [ -f "./$PROG" ]; then
    ./"$PROG" "$@"
elif [ -f "./$PROG.exe" ]; then
    ./"$PROG.exe" "$@"
else
    echo "Executable $PROG not found. Please run ./build.sh or make first."
    exit 1
fi

