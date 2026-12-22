# NSS Golf Practice overlay

![Example Screenshot of how this looks rn](.github/assets/screenshot.jpg)

A Tesla / Ultrahand overlay (`.ovl`) for Nintendo Switch Sports golf practice. You can force
the pin position, the wind strength and the wind direction, and start or skip to any hole of a
round (skipped holes are scored as par), so you don't have to reroll.

**This currently only works on the latest version (v1.5.0).**

## Install
0. Get the latest ovl from the Releases page
1. Atmosphère plus nx-ovlloader and Tesla Menu or Ultrahand Overlay.
2. Copy `nss-golf-overlay.ovl` to `sd:/switch/.overlays/`.
3. Start Switch Sports, open the Tesla/Ultrahand menu with your usual button combo
   and pick NSS Golf Practice.

## Usage Notes
- pin and wind are rolled when a hole loads, so a change applies to the
*next* hole you load. The current hole does not change. The start-hole patch applies when a round's
hole list is built, so set it before you start the round.
- Patches stay in game memory after you close the overlay, until you restore them or the game exits. Because the game code is actively overwritten you probably want to restore it :)
- every hole before the current round position that was never played is written as
par for every player/team (played, not maxed out). The current hole and later holes are never
touched.


## Building

```
git submodule update --init
docker run --rm -u $(id -u):$(id -g) -v $PWD:/src -w /src devkitpro/devkita64 make
```
The output is `nss-golf-overlay.ovl`.


## Donations
In case u found this useful or u got a WR or smth... please don't hesitate to leave a small donation [on my buymeacoffee](https://buymeacoffee.com/azalea_)

## License notes

- `source/dmnt/*` is GPLv2 (Atmosphère).
- libtesla is GPLv2.
