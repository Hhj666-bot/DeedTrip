# DeedTrip · 地契之旅

**English** · [简体中文](./README.zh-CN.md)

DeedTrip is a property trading board game for **2–8 players on Windows**. Buy cities, upgrade them, and collect rent to build your net worth. Play against bots, take turns on one PC, or host a game on your local network. All three maps support every player count.

[Download for Windows x64](https://github.com/Hhj666-bot/DeedTrip/releases/latest/download/DeedTrip-Windows-x64.zip) · [All releases](https://github.com/Hhj666-bot/DeedTrip/releases)

**Co-authors**　[Hhj666-bot](https://github.com/Hhj666-bot) · [HemXu](https://github.com/HemXu)

![An eight-player game of DeedTrip showing flag backgrounds and ownership strips](./docs/board.png)

## Quick start

The game interface is in Simplified Chinese. This guide includes the Chinese labels you'll see on screen.

1. Extract the entire `DeedTrip-Windows-x64.zip` archive and double-click `DeedTrip.exe`. Keep the DLLs and plugin folders beside the executable. No separate Qt installation or video codecs are needed. If you used the build script, run `dist/DeedTrip.exe`.
2. Choose a player count, round limit, and map. The default is four players and 20 rounds on Classic Tour. The board around the menu previews the selected route.
3. Pick a mode below. On your turn, click **Roll** (掷骰子). Depending on where you land, you can buy a property (购入), upgrade it (升级), or pass (放弃并结束). Click **End turn** (结束回合) when prompted.

| Mode | Players | How to start |
| --- | --- | --- |
| Solo (人机对战) | You and 1–7 bots | The player count on the home screen includes you. Turn on 电脑快进 to speed up bot turns. |
| Shared PC (同屏对战) | 1–8 humans and 0–7 bots | Choose humans and bots separately on the next screen, for a total of 2–8 players. |
| LAN (局域网) | 2–8 players, including any bots | The host can start as soon as two seats are filled. Bots are optional and off by default. |

## Play on one PC

Choose **Shared PC** (同屏对战), then set the number of humans (真人人数) and bots (电脑人数). For a four-player game with a friend, choose **2 humans and 2 bots**. Choose zero bots for an all-human game. The top of the screen shows the total and the pieces in play.

Grayed-out choices would put the total outside the 2–8 player range. Changing the human count adjusts the bot count if needed. One human needs at least one bot, and eight humans fill every seat.

Pick a map and round limit, then click **Start game** (开始对局). Take turns in seat order. Bots play automatically. Use 电脑快进 at the top to speed up their turns. After the game, choose **Play again** (再来一局) to reuse the same settings.

## Bot difficulty

Choose **电脑难度** on the home screen for Solo or in the Shared PC setup. In a LAN lobby, the host sets the difficulty on each bot's row. Mix levels freely. Each bot defaults to **Medium**, including temporary replacements for disconnected guests. All levels use the same die, starting cash and bank rules.

| Level | Decisions |
| --- | --- |
| Easy (低) | Favors inexpensive deeds, keeps a large cash reserve, upgrades a city at most once and only responds to trades. |
| Medium (中) | Keeps cash for expenses but spends more on upgrades, premium cities and completing a country. May borrow to finish a set. Bids for cities, airports and utilities. |
| Hard (高) | Estimates opponents' landing chances over the next two rolls. Weighs extra rent across affected deeds against financing costs. Considers the other player's gains in trades and tries to preserve valuable sets during bankruptcy protection. |

From round 3, a bot may offer cash for a deed at the start of your turn. Press **T** to review it. Play continues without a pop-up. Each buyer and each recipient must wait four rounds between bot offers. Bots skip the final round and wait while any trade is pending.

## Choose a map

| Map | Spaces | Suggested players | Route |
| --- | ---: | --- | --- |
| Small · Coastal Loop (沿海小环线) | 32 | 2–3 | 17 cities in 5 countries. Short laps take you from Dalian to Sydney via Busan, Kobe, and Da Nang. |
| Medium · Classic Tour (经典环游) | 40 | 4–5 | 22 cities in 7 countries. Six three-city sets and one four-city set make this a good first game. |
| Large · World Tour (环球大航线) | 52 | 6–8 | 31 cities in 8 countries. Egypt has three cities, and the other seven countries have four each. |

Try eight players on Coastal Loop for frequent encounters, or play 40 rounds on World Tour for more chances to upgrade.

## Play over a LAN

Use the same build on every PC. This source tree targets **v2.6.0** and synchronizes individual bot levels. Its rooms are incompatible with v2.5.0 and earlier. The download link above points to the latest published release.

### Host or join a room

1. **Host** — Open 局域网, enter a nickname (我的昵称), choose a round limit, and click **Create room** (创建房间). The default game port is TCP 3002. You can change it if it's already in use.
2. **Guests** — Open 局域网, enter a nickname, find the host under **Nearby rooms** (附近的房间), and click **Join** (加入). You can also enter the host's IPv4 address and port manually.
3. **In the lobby** — Only the host can adjust starting cash, the loan rate, map, bot count and difficulty. Guests see changes immediately. Each bot takes one seat. If the room is full, remove a bot to make room for a friend.
4. **Start** — The host can click 开始对局 as soon as there are at least two players, including bots. Two humans can play on their own, or the host can play with up to seven bots.

Nicknames can be up to six characters long. Leave yours blank to use a seat name such as 玩家 1. The game adds a number to distinguish duplicate names. Open **Chat** (聊天) at the top to send messages. After the game, the host can start a rematch with 再来一局.

### Disconnects, reconnects, and taking over a bot

- **During the first 60 seconds**, the host reserves a disconnected guest's seat if the guest is still in the game. Their player card shows a countdown. Play continues until it's their turn.
- **To reclaim your seat**, let the client reconnect automatically or reopen the game on the same PC and join through the room list or the host's address. The game saves the last room ID and reconnect credentials under your Windows user account. A nickname alone won't restore a seat. If you run several clients on one PC, keep the original window open.
- **When the timer expires**, a bot continues from the same point in the turn. The seat is now open to anyone. Returning players must also choose a seat.
- **To join mid-game**, look for a room marked 选座. Enter a nickname, compare each bot's cash, net worth, and location, then click **Take over** (接管). You can take over an original bot or one that replaced a disconnected player. Reserved seats and bankrupt players are unavailable. The host processes competing requests in the order they arrive.
- **When you take over**, you inherit the piece, cash, outstanding loan, properties, upgrades, position, and turn progress. Check the loan balance and interest on the seat list before choosing. If the bot already rolled, you play that roll. Your net worth chart starts when you join.
- **When someone leaves the lobby**, their seat opens immediately. The host's PC runs the game. If the host leaves or closes the app, the room closes. There is no host migration or offline save. A rematch keeps connected players and original bots nobody took over. It drops temporary bots that were covering for disconnected guests.

### If you can't find a room

- Discovery uses UDP 3003. Broadcasts may stay within one subnet, even on a shared campus network. A running game disappears when there are no seats to take over or reclaim.
- In the lobby the host can switch adapters (切换网卡) and copy the address (复制地址). Paste the full `IPv4:port` into the guest's address field and click 加入. Only use `127.0.0.1` for multiple windows on one PC.
- If refused, check the room and port. If the connection times out, check the host's firewall permissions and whether the network allows devices to communicate. Try a trusted hotspot that allows peer connections. Direct joins still require TCP connectivity.
- Use a trusted LAN. Rooms have no password and connections are unencrypted. Keep the game ports off the public internet.

## Rules

Before playing, set **starting cash** (初始金额) in $100 steps from $100 to $10,000. The default is $1,000 for every player, including bots. Only the host can adjust this in a LAN game. Roll one six-sided die per turn. Collect $200 for passing Start or $300 total for landing on it.

- **Cities** — Buy an unowned city or upgrade one you own when you land on it, up to level 5. Purchases and upgrades can leave you with $0. Visitors pay rent based on the city's current level.
- **Country sets** — Own every city in a country to raise rent at every level in that country. A **3-city set adds 20%** and a **4-city set adds 30%**. Owning three of four gives no bonus. The increase rounds to the nearest dollar, with a $1 minimum. Airports and utilities are separate. Click a city to see its set and current rents.
- **Airports and utilities** — Airport rent is $25 times the number of airports held by that owner. At the waterworks or electric company, pay four times the die roll, or ten times the roll if one player owns both.
- **Special spaces** — Treasure chests pay cash. Chance can give you money or cost you money. Vacation Island pays $300. If sent to jail, move to Just Visiting and skip your next turn. Landing on Just Visiting normally carries no penalty.
- **Winning** — Bankrupt players return all properties to the bank and their outstanding loans are cleared. The last player standing wins immediately. After 20 or 40 rounds, the remaining players rank by net worth, with ties allowed. Net worth equals cash plus property prices and upgrade costs minus outstanding principal. Unlimited games continue until one player remains. If interest eliminates everyone in the same round, the game ends in a draw.

Click a space to see its deed and rent schedule. The flag background marks the country. A colored strip and a small piece identify the owner. Unowned spaces have no strip. Dots show the upgrade level. Hover over a player card to highlight that player's properties. On the results screen, hover over the chart to inspect net worth by round.

### Bank loans

Click **Bank** (银行) at the top or press **L**. Choose an amount in **$100 increments** and click **Borrow** (借入) or **Repay** (还款). Each player can owe up to **$1,000**. Borrowing and repaying leave your turn and die roll intact.

- Borrow on your turn, including while deciding whether to buy or upgrade. You can repay early with the cash you have. In solo and LAN games, you can also repay during another player's turn. On a shared PC, only the current player controls their account.
- Set **贷款利率** before play in any mode, from **0% to 10%** in steps of one percentage point. The default is **3% per round**. Only the LAN host can change it. The rate stays fixed during the game and carries over to a rematch.
- At the end of each round, including skipped turns and the final round, the bank charges simple interest on the unpaid balance. Borrow $500 and repay $200 before the round ends and you pay $9 at the default rate. Interest payments do not reduce principal.

### Trade with another player

Press **T** or click **交易** at any time. Choose a recipient, enter the cash each side will pay, and select one or more deeds on either side. On a shared PC, first select the human making the offer. The recipient opens the highlighted trade button and can only accept or reject the exact offer. Bot decisions depend on the selected difficulty.

Offers do not stop play. A new offer replaces your previous unanswered offer. If either party's cash, debt, or properties change, or a player disconnects, their pending offers expire. Transferred properties keep their upgrades. Country bonuses update immediately.

### Sell to the bank and recover from a deficit

Select a property you own or open **银行 → 地产回收**. The bank pays **70% of the original price plus 70% of all upgrade costs**, regardless of trade history. A $200 property with $100 in upgrades pays $210. The property becomes unowned and loses all upgrades.

**$0 is still in play.** A negative balance after rent, fees, or interest triggers bankruptcy protection. Borrow or sell properties until you have **at least $1**. Reaching $0 during recovery is insufficient. If all available credit and property sales combined cannot restore a positive balance, the player goes bankrupt. The bank covers any shortfall so the owner always receives full rent. Round-end interest is charged once, even when several players need to recover.

### Controls

| Control | Action |
| --- | --- |
| Space | Roll, or end the turn when there is no purchase decision |
| B | Buy or upgrade |
| L | Open the bank |
| T | Make or review a trade |
| E | Pass on a purchase and end the turn, or end a regular turn |
| F11 / Esc | Toggle full screen / Go back |
| Mouse wheel | Scroll through earlier entries in the full log (全部记录) or chat (聊天) |
| Enter | Send a message while the chat input is focused |

## Build from source

Open `CMakeLists.txt` in Qt Creator with a Qt 6.5 or newer desktop kit. The project uses C++20, CMake 3.21 or newer, Qt Widgets, Qt Network, and Qt Test. The tested Windows setup uses Qt 6.8.3, MinGW 13.1 x64, CMake, and Ninja.

For a command-line build, open PowerShell in the repository root with CMake and Ninja on your `PATH`. Adjust the Qt and MinGW paths for your installation.

```powershell
./build.ps1 -Qt C:\Qt\6.8.3\mingw_64 -MinGW C:\Qt\Tools\mingw1310_64
```

The script builds the game, runs the tests, deploys to `dist/`, and creates the Windows and source archives. To rerun just the tests, use a shell with the Qt and MinGW runtime libraries on your `PATH`.

```powershell
ctest --test-dir build --output-on-failure
./build/game_tests.exe --full-grace
./build/bot_tests.exe --holdout
```

The standard suite shortens the reconnect window. Use `--full-grace` to test the full 60 seconds as well. Tests cover 630 simulated games across all three maps and player counts from 2 to 8, local TCP games, UDP discovery, reconnects, competing seat requests, and UI interactions. The bot suite adds 189 games across lobby settings and 3,600 games with all three levels rotating through the seats on identical per-seat dice sequences. Ties split the win. Window screenshots are saved in `build/`.

Use `--holdout` for 10,800 games with a separate set of dice sequences. With default cash and interest, adjacent bot levels must finish at least 10 percentage points apart overall and 5 points apart within each round limit. These simulations exclude human trades.

| File | Responsibility |
| --- | --- |
| `src/board.cpp` | Routes, cities, prices, and rent schedules |
| `src/game.*` | Dice, actions and scoring |
| `src/bot.cpp`, `tests/bots.cpp` | Bot decisions, trade valuation and simulated matches |
| `src/trade.cpp`, `src/tradeui.cpp` | Offers, settlement and property sales |
| `src/session.*` | Host decisions, seats, state synchronization, reconnects, and takeovers |
| `src/finder.*` | LAN broadcasts and room discovery |
| `src/art.*`, `src/window.*` | Drawing, animation, and interaction |
| `tests/tests.cpp`, `tests/smoke.cpp` | Rules, networking, and UI tests |

## Runtime libraries

The Windows package dynamically links Qt 6.8.3 Core, Gui, Widgets, Network, and related plugins under the GNU LGPL v3. Copyright belongs to The Qt Company Ltd. and other contributors. The matching qtbase source is available in the [Qt archive](https://download.qt.io/archive/qt/6.8/6.8.3/submodules/). The package includes the LGPL v3 and GPL v3 texts in `licenses/gcc/COPYING3.LIB` and `licenses/gcc/COPYING3`. See `licenses/` for the other runtime licenses and the GCC Runtime Library Exception.
