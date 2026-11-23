# Server Setup
Native x86_64 build (tested on Ubuntu 26.04). Details on everything below:
[Source/Server/README.MD](Source/Server/README.MD).

## Initial Setup
1. Open a terminal and `cd` to the `Source/Server` directory
2. `make deps` installs the needed packages (compiler, libraries, python3, Caddy, gdb)
3. `make` builds, `make install` deploys (sudo)
4. Make a web admin account: `merc-server --data-dir /home/merc admin-user add <name> admin`

`make install` copies the server to `/home/merc`, installs the `merc` systemd service, the
website and Caddy in front of it (`make install SITE_ADDRESS=your.domain` for HTTPS with an
automatic certificate). The world is `/home/merc/world.db`: an existing one is kept, an old
server's `.dat/` files are brought in once, and a new install gets a fresh world made from
`content/`. `make install-data` replaces it with a fresh one (the old one is kept).

## Give Your Players a Client
There is no main server, so the client is built for yours: in `Source/Client`,
`make dist SERVER=your.domain` (Linux) and `make dist PLATFORM=windows SERVER=your.domain`
(Windows) make ready-to-share packages in `Source/Client/dist/` (`.tar.gz` / `.zip`, with
instructions for the players). Add `:port` if the server doesn't use 5555. Players can also start any client with
`-h <host> -p <port>`. Details: [Source/Client/README.MD](Source/Client/README.MD).

## After a Change
1. `cd Source/Server`
2. `make`, then `make install` (then `sudo systemctl restart merc` if the service runs)

## To Start the Server
* As a service (keeps running after you log out, starts at boot, restarts after a crash):
  * `sudo systemctl enable --now merc`
  * `merc-server attach` in `/home/merc` gives you its console (`detach` leaves it running)
* In a terminal:
  * `cd /home/merc` and run `./merc-server serve`; the terminal is the server's console (type `help`)

## To Shut Down
* The service: `sudo systemctl stop merc`, or `merc-server stop <minutes> [reason]` to warn the players first
* In a terminal: type `shutdown`, or press `CTRL + C`
* The world is saved to `world.db` every few seconds, so even after a crash the server just
  starts again from the last save. `merc-server restore` goes back to an older checkpoint on purpose.
