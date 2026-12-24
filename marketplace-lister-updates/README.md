# Marketplace Lister Updates

This archive contains drop-in C++/Win32 helpers for the three requested changes:

1. **Pre-populated Sites Dropdown (`PopulateSiteDropdown`)**
   Includes Eldorado, G2G, PlayerAuctions, ZeusX, FunPay, Skycoach, IGVault, and Gameflip by default, while preserving any custom sites without duplicates.

2. **Repeat Count Control (`CreateRepeatCountControls` / `GetRepeatCount`)**
   Adds a `Count: [ 1 ]` numeric edit box (`IDC_EDIT_REPEAT_COUNT = 1045`) to replace delay-based posting. Always defaults to at least `1`.

3. **"All Platforms" Fallback (`GetSitePlatforms` / `ResolveTargetPlatforms` / `PublishWithCountAndPlatforms`)**
   If the selected platform is `"All Platforms"` and the target site doesn't support an `"All Platforms"` value (e.g. G2G, PlayerAuctions, ZeusX, FunPay), it automatically loops through all individual platforms supported by that site and posts the same account on each one.

## Integration

1. Copy `marketplace_lister_helpers.hpp` into your project folder alongside `main.cpp`.
2. Add `#include "marketplace_lister_helpers.hpp"` to `main.cpp`.
3. Follow `integration_example.cpp` to wire `PopulateSiteDropdown`, `CreateRepeatCountControls`, and `PublishWithCountAndPlatforms` into your `WM_CREATE` and `WM_COMMAND` handlers.
