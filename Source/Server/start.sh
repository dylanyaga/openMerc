#!/bin/bash
# starts the server in the background and follows its log (Ctrl+C stops following, not the server)

clear
./merc-server serve || exit 1
tail -f server.log
