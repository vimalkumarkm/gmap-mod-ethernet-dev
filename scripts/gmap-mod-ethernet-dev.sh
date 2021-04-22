#!/bin/sh

name="gmap-mod-ethernet-dev"

case $1 in
    start)
        $name -D
        ;;
    stop)
        killall $name
        ;;
    boot)
        sleep 15
        $name -D
        ;;
    shutdown)
        killall $name
        ;;
esac
