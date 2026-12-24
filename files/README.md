# Marketplace Lister

## Install
Replace src/main.cpp, include/site_editor.hpp and MakeFIle with these (back up first).
Keep json.hpp, attr_editor.hpp and your JSON files. Build with: mingw32-make

## Give it to another PC
Send build/app.exe plus your eldorado_*.json files in the same folder.
Never send your api_config.json or ai_config.json: each person uses their own keys.

## Main image and platform IDs (do once)
Eldorado's Seller API does not document photo uploads, so the picture must already be on Eldorado.
1. On the website, start an account offer, add your picture and pick Battle.net.
2. Press F12, open the Network tab, then publish.
3. Click the create-offer request and look at its payload.
4. Copy the {...} after "mainOfferImage" into the app's Main image box.
5. Copy "tradeEnvironmentId" into the box next to Battle.net.
6. Repeat for PlayStation and Xbox to get their IDs.

## Platforms and accounts
Each ticked platform gets its own listing. Accounts = listings per platform.
If one account is listed on two platforms, remove the other listing when it sells.

## AI mode
Create ai_config.json:
{"format":"openai","host":"api.openai.com","path":"/v1/chat/completions","apiKey":"KEY","model":"MODEL"}
For Claude use format "anthropic", host "api.anthropic.com", path "/v1/messages".
The AI fills the form (title, description, price, count). You press Post.
