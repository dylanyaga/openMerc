#!/bin/bash
# Starts the server. With tmux installed it runs in a detached tmux session
# called "merc" (attach with: tmux attach -t merc; detach again with Ctrl+B D).
# Without tmux it runs right here. Either way the log is also in server.log;
# stop it with the console command "shutdown", Ctrl+C, or ./shutdown.sh.
cd "$(dirname "$0")" || exit 1

if command -v tmux >/dev/null 2>&1; then
	if tmux has-session -t merc 2>/dev/null; then
		echo "A tmux session 'merc' already exists: tmux attach -t merc"
		exit 1
	fi
	tmux new-session -d -s merc './merc-server serve; echo "merc-server exited ($?), press Enter"; read' || exit 1
	echo "Server started in tmux session 'merc'. Attach: tmux attach -t merc (detach: Ctrl+B D)"
else
	exec ./merc-server serve
fi
