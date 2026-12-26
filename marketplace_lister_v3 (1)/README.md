# Marketplace Lister

Creates game account listings from one window.

## Run it (no compiler needed)
1. On GitHub: **Code → Download ZIP**, then extract the whole ZIP.
2. Open the `build` folder and double-click `app.exe`.
3. The screen opens in Microsoft Edge (required). Windows may warn that the app is unsigned.

The app keeps running for about 3 minutes after you close the window.

## Sites
| Site | Status |
|---|---|
| Eldorado | Has posted successfully (earlier version) |
| GameBoost | Has created a draft; automatic listing not confirmed |
| SkyCoach | Added, not confirmed |
| PlayerAuctions | Added, not tested |
| U7Buy | Added, not tested |

G2G, ZeusX and Eloboost are not included.

## API keys
Press **Configure APIs**. Blank boxes keep the saved key.
Keys are stored as plain text in `api_config.json`. Keep this repository private.

## Posting
1. Pick a site on the left and fill in a tab.
2. Add pictures and check the price and currency.
3. Press **Post listings**, then check the offer on the site.

- **Eldorado:** tick only ONE platform and keep **Times** at 1. Each extra platform or repeat creates another listing of the same account.
- **Stock:** only enter accounts you really have.
- **Logins** are not saved. Enter them each time.
- **Pictures for GameBoost** are uploaded to ImgBB and can be seen by anyone with the link.
- When an account sells, remove it from every other site.

Two people using the same keys use the same seller account: don't both post the same accounts.

## Build (developer only)
Close the app, then run from the main folder:

    mingw32-make

Only `src/ui_app.cpp` is compiled; it includes `src/main.cpp`.

## AI mode
The code is in `main.cpp`, but the current screen has no AI box yet.