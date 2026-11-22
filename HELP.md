# Server Setup
Native x86_64 build (tested on Ubuntu 26.04); the data files and protocol keep the original i386 layout.

## Initial Setup:
1. Open a terminal and `cd` to the `Source/Server` directory
2. Run `make deps` to install the needed packages (compiler, libraries, Apache for the web world editor)
3. Run `make` to build, then `make install` to deploy
4. Run `make editor-password` to set the password of the web world editor (`/cgi-imp/acct.cgi`);
   until then it is locked

`make install` copies the server to `/home/merc`, installs the `merc` systemd service, the
web-based editors with their Apache configuration, and the website. It never overwrites existing
world data; use `make install-data` to replace it with the repo snapshot.

## To Compile, after initial Setup:
1. Open a terminal and `cd` to the `Source/Server` directory
2. Run `make` to build, then `make install` to deploy (then `sudo systemctl restart merc` if the service runs)

## To Start the Server:
* As a service (keeps running after you log out, starts at boot, recovers after a crash):
  * `sudo systemctl enable --now merc`
  * `merc-server attach` in `/home/merc` gives you its console (`detach` leaves it running)
* In a terminal:
  * `cd /home/merc` and run `./merc-server serve`; the terminal is the server's console (type `help`)

## To Shutdown:
* The service: `sudo systemctl stop merc`, or `merc-server stop <minutes> [reason]` to warn the players first
* In a terminal: type `shutdown`, or press `CTRL + C`
* Either way the world is saved cleanly. After a crash, the service restores the newest checkpoint
  by itself; by hand, `merc-server serve` explains the choices.
