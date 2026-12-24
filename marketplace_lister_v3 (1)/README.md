# Marketplace Lister

## Install
Replace src/main.cpp, include/site_editor.hpp and MakeFIle with these (back up first).
Keep json.hpp, attr_editor.hpp and your JSON files. Build with: mingw32-make

## Give it to another PC
Send build/app.exe plus your eldorado_*.json files in the same folder.
Never send your api_config.json or ai_config.json: each person uses their own keys.

## Pictures
Save your real key, then press Add images. The first picture picked (JPG/PNG, up to 10 MB) is uploaded and fills Main image.
This uses an image route outside the documented Seller API, so Eldorado may refuse it (HTTP 401/403).

## Platform IDs (do once)
Press Auto-fill to read them from your existing offers (untested). Otherwise copy "tradeEnvironmentId" from the website's create-offer payload (F12, Network).

## Platforms and accounts
Each ticked platform gets its own listing. Accounts = listings per platform.
If one account is listed on two platforms, remove the other listing when it sells.

## AI mode
Create ai_config.json:
{"format":"openai","host":"api.openai.com","path":"/v1/chat/completions","apiKey":"KEY","model":"MODEL"}
For Claude use format "anthropic", host "api.anthropic.com", path "/v1/messages".
The AI fills the form (title, description, price, count). You press Post.

## Other sites
"Post on other sites" opens G2G, GameBoost, PlayerAuctions and Skycoach one by one, copies title,
description and price, and shows your pictures folder. You paste, drag the pictures in and submit.
Platforms with no Eldorado ID share one listing without a platform.

## Brother's PC
Copy app.exe into a new folder. He enters his own key and picks pictures from his own PC.
