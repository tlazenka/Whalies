#!/bin/sh
# In the place of Fossil, for the scripts of the desk: it says what Fossil says when it serves the pages of a repository, and serves none.
case $1 in
rebuild)
    [ -s "$2" ] || { echo "there is no repository" >&2; exit 1; }
    echo "  100.0% complete..."
    ;;
server)
    echo "Listening for HTTP requests on TCP port localhost:8099, IPv4 and IPv6"
    exec sleep 60
    ;;
esac
