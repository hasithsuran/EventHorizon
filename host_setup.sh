#!/bin/bash
# host_setup.sh — run on the host (not in the container) after each reboot.
#
# Only the GUI needs host setup: let the dev container's apps open windows on
# the host's X11 display. CAN needs nothing on the host any more: vcan0 is
# created inside the container (scripts/setup-vcan.sh) and is not visible here.

set -e

# Allow local containers to connect to the X server
xhost +local:docker
