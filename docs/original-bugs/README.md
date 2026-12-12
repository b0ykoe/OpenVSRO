# Bugs found in the original binaries

The rewrite reproduces the original behaviour, bugs included, so it can replace the original
executables one to one. Every bug found while porting is written down here so it can be fixed
later in a separate pass. In the code each one is marked with `// BUG(<ID>)`.

One file per bug: where it is (module, address, rewrite file), what the original does, what
that causes, and a suggested fix. Severity is a rough guess: **crash** (can take the process
down), **wrong** (wrong result or lost data), **minor** (cosmetic, leak, dead code).

| ID | Area | Severity | Summary |
|---|---|---|---|
| [BSNET-001](BSNET-001.md) | CMsg | wrong | String writes clamp without the 2-byte length prefix and throw instead of truncating |
| [BSNET-002](BSNET-002.md) | CMsg | crash | Reading past the end of a received packet crashes the process on purpose |
| [BSNET-003](BSNET-003.md) | CMsg | wrong | String reads in pop-back mode return without reading and leave the output unchanged |
| [BSNET-004](BSNET-004.md) | CMsg | minor | Constructor copies an uninitialised pointer into the WSABUF (overwritten right after) |
| [CL-001](CL-001.md) | sro_client LogViewer | minor | Saved log lines are cut at 49 characters (EM_GETLINE size word written as the text "1") |
| [CL-002](CL-002.md) | sro_client LogViewer | crash | Closing a log window reads the viewer after its own WM_DESTROY handler deleted it |
| [CL-003](CL-003.md) | sro_client LogViewer | crash | CloseAll advances the map iterator of the entry the close just erased |
| [CL-004](CL-004.md) | sro_client text parser | minor | Wide sign test looks at the low byte only |
| [CL-005](CL-005.md) | sro_client text parser | wrong | ReadDouble exponent and validity flag handling |
| [CL-008](CL-008.md) | sro_client CTga | wrong | TGA row order bit and run-length packets crossing a row |
| [CL-014](CL-014.md) | sro_client CItemReuseDelayManager | minor | The delay rate divides by a zero total time |
| [CL-0930](CL-0930.md) | sro_client CLDDRAW | minor | ReleaseDirectDraw clears the DirectDraw pointer before releasing it (leak; unreachable) |
| [CL-0931](CL-0931.md) | sro_client CLDDRAW | minor | Lock passes sizeof(DDSURFACEDESC) as the DDSURFACEDESC2 size (lock fails; unreachable) |
| [CL-0965](CL-0965.md) | sro_client CMsgStreamBuffer | minor | WriteBytes allocates a spare empty node when a write fills exactly 4096 bytes |
| [DB-005](DB-005.md) | Database | wrong | Delete by key executes only the WHERE clause |
| [DL-002](DL-002.md) | DownloadServer | wrong | `USER_LIMIT` counts every engine session, server connections included |
| [FM-001](FM-001.md) | FarmManager (2007 framework) | wrong | A refused second cord session is still treated as established; patch data dropped and handshake replies sent to the closed session |
| [FM-002](FM-002.md) | FarmManager (2007 framework) | wrong | Without a cord, the 0x6005 query lists every body the server cannot reach |
| [FWAPP-003](FWAPP-003.md) | Server app | wrong | Private-address test compares bit subsets instead of prefixes |
| [FWAPP-011](FWAPP-011.md) | Server app | wrong | The patch-file directory is formatted but never appended |
| [FWUTIL-007](FWUTIL-007.md) | Date/time | wrong | Local smalldatetime ignores daylight saving time |
| [GFX-010](GFX-010.md) | GFXFileManager | wrong | Import/ExportDirectory with overwrite copy into `<name>\<name>` when the directory exists |
| [GW-002](GW-002.md) | Gateway | wrong | One shard without an AgentServer ends the shard map build |
| [GW-006](GW-006.md) | Gateway | minor | Notice count of 0xA104 wraps at 256 |
| [GWCERT-004](GWCERT-004.md) | Gateway cert | minor | The reserve captcha images of the start-up are never made |
| [GWCERT-008](GWCERT-008.md) | Gateway cert | wrong | Yahoo age check takes its last field from the wrong string |
| [GWCERT-009](GWCERT-009.md) | Gateway cert | wrong | Joymax login-fail notice repeats the login request when parsing fails |
| [GWCERT-011](GWCERT-011.md) | Gateway cert | wrong | Captcha failure counts per address never reset |
| [GWCERT-012](GWCERT-012.md) | Gateway cert | minor | Handlers read the result row when the query returned none |
| [MM-003](MM-003.md) | MachineManager | wrong | WM_CLOSE to a windowless module goes to MachineManager's own queue; the module is always killed after the timeout |
| [NET-003](NET-003.md) | NetEngine | wrong | `Connect` and `AddKeepAliveTarget` resolve the bind address but never use it |
| [NET-007](NET-007.md) | NetEngine | wrong | A session whose socket cannot be attached stays registered after its connect event |
| [NET-008](NET-008.md) | NetEngine | wrong | A file transfer offset only moves the byte counter, not the file position |
| [NET-011](NET-011.md) | NetEngine | wrong | Accepted sessions are announced before the peer address is stored |
| [SEC-001](SEC-001.md) | Security | wrong | Blowfish encryption does not pad buffers shorter than 7 bytes and reads 8 source bytes |
| [THREAD-005](THREAD-005.md) | Threads | crash | Task destructor clears its thread manager first, so worker threads are never stopped |
| [SOCK-005](SOCK-005.md) | Sockets | crash | A datagram without a message task is released twice (unreachable today) |
| [AS-002](AS-002.md) | AgentServer | wrong | A session ID 0 stops the 0x220A multi-session relay |
| [AS-005](AS-005.md) | AgentServer | minor | 0x6103 compares the token with an unset address when the peer address is unknown |
| [SM-002](SM-002.md) | SR_ShardManager DB records | minor | A blank CHAR column is stored as one blank instead of an empty string |
| [SM-003](SM-003.md) | SR_ShardManager DB records | minor | COS owner changes are never marked for the database update |
| [SM-004](SM-004.md) | SR_ShardManager DB records | minor | Resetting a server event reward does not mark RewardID for the update |
| [SM-009](SM-009.md) | SR_ShardManager reference data | minor | Siege rows out of service are loaded |
| [SM-011](SM-011.md) | SR_ShardManager reference data | major | A _RefRentItem row out of service stops the build |
| [SM-020](SM-020.md) | SR_ShardManager reference data | minor | The silk price check of the package items never fails |
| [SM-030](SM-030.md) | SR_ShardManager reference data | minor | A rejected _RefDropItemGroup row is kept in group 0 |
| [SM-031](SM-031.md) | SR_ShardManager reference data | major | A _RefMonster_AssignedItemRndDrop row out of service fails the reference build |
| [SM-033](SM-033.md) | SR_ShardManager reference data | wrong | A customizing drop of group 16 is written over the monster's Except columns |
| [SM-083](SM-083.md) | SR_ShardManager shard DB | minor | The mixed-case table names of the SQL keyword check never match |
| [SM-101](SM-101.md) | SR_ShardManager climate | minor | Rain and snow amounts wrap instead of being held at 255 |
| [SM-102](SM-102.md) | SR_ShardManager game worlds | minor | A reused game world layer keeps the old create parameter list |
| [SM-111](SM-111.md) | SR_ShardManager association reputation | minor | Unknown temple codes count as Anubis |
| [SM-112](SM-112.md) | SR_ShardManager association reputation | minor | A Haroeris draw has no winner |
| [SM-114](SM-114.md) | SR_ShardManager guild siege authority | minor | The missing member check of the siege authority never fires |
| [SM-132](SM-132.md) | SR_ShardManager schedules | minor | DeleteInstance destroys the running job copy as IScheduleJob |
| [SM-137](SM-137.md) | SR_ShardManager server events | minor | The delayed job heap is ordered by the delay, not by the due time |
| [SM-139](SM-139.md) | SR_ShardManager server events | major | A recycled CServerEvent cannot be attached again |
| [SM-145](SM-145.md) | SR_ShardManager schedules | minor | The running copy of a schedule job is never freed |
| [SM-161](SM-161.md) | SR_ShardManager flag world | minor | Flag world level request keeps the JID of a participant who went offline |
| [SM-163](SM-163.md) | SR_ShardManager battle arena | minor | Party arena layer opened before the party members are looked up |
| [SM-164](SM-164.md) | SR_ShardManager battle arena | minor | Random arena team keeps the level of the removed member |
| [SM-165](SM-165.md) | SR_ShardManager battle arena | minor | Party and guild level lists are not cleared before the team building |
| [SM-200](SM-200.md) | SR_ShardManager guilds | minor | A guild level-up whose master is offline is answered as a failure |
| [SM-202](SM-202.md) | SR_ShardManager guilds | minor | The GP history clean-up result of a guild load is never checked |
| [SM-203](SM-203.md) | SR_ShardManager guilds | major | A guild war start that fails is answered as success or not at all |
| [SM-241](SM-241.md) | SR_ShardManager party matching | minor | The master's party matching notice names the requester |
| [SM-242](SM-242.md) | SR_ShardManager party matching | minor | A failed accepted party matching join keeps the entry locked |
| [SM-271](SM-271.md) | SR_ShardManager party matching | minor | A party matching entry that fails to write leaves bytes in the list page |
| [SM-273](SM-273.md) | SR_ShardManager training camps | minor | A failed accepted mentor application keeps the recruit entry locked |
| [SM-275](SM-275.md) | SR_ShardManager training camps | minor | Training camp honor points are cut to one byte |
| [SM-276](SM-276.md) | SR_ShardManager training camps | minor | A failed camp disband removes the members from the character map |
| [SM-277](SM-277.md) | SR_ShardManager votes | major | A reused vote keeps the tally of the previous vote |
| [SM-302](SM-302.md) | SR_ShardManager shard maintainer | minor | A failed revive statement is reported as a restored character |
| [SM-305](SM-305.md) | SR_ShardManager one-by-one processor | minor | Silk history queries leak their message in the group 3 divisions |
| [SM-316](SM-316.md) | SR_ShardManager admin queries | minor | The siege data answer counts requests it does not write |
| [SM-341](SM-341.md) | SR_ShardManager admin queries | major | Item edits put unchecked names from the item row into the statement |
| [SM-350](SM-350.md) | SR_ShardManager admin queries | minor | Some magic options replace the item description built so far |
| [SM-403](SM-403.md) | SR_ShardManager main process | minor | A failed character create is acknowledged twice |
| [SM-434](SM-434.md) | SR_ShardManager main process | minor | The temple request gets no answer when a temple has no schedule |
| [SM-435](SM-435.md) | SR_ShardManager main process | minor | The character rename answers the JID as error code |
| [SM-436](SM-436.md) | SR_ShardManager main process | minor | An unknown rename type leaks the answer |
| [GS-004](GS-004.md) | SR_GameServer agent messages | wrong | CAgentMsg sends wrong client lists to agents with more than 1019 clients |
| [GS-005](GS-005.md) | SR_GameServer agent jobs | minor | The town return of AJStateChanger keeps the job alive |
| [GS-020](GS-020.md) | SR_GameServer client configuration | minor | Resetting the client configuration does not reset the option records |
| [GS-040](GS-040.md) | SR_GameServer reference data | minor | A random value of an empty parameter range is 0 instead of the minimum |
| [GS-041](GS-041.md) | SR_GameServer reference data | minor | The skill level cost uses a stale or uninitialised grade |
| [GS-100](GS-100.md) | SR_GameServer buy-back | minor | A refused sale still drops the oldest buy-back item |
| [GS-161](GS-161.md) | SR_GameServer lobby | minor | A duplicated JID at the world exit deletes the other lobby entry and leaks the new one |
| [GS-180](GS-180.md) | SR_GameServer character data load | minor | The binding options of the avatar inventory are selected with the item columns |
| [GS-200](GS-200.md) | SR_GameServer database jobs | minor | The gold of a trade is logged only when it is negative |
| [GS-201](GS-201.md) | SR_GameServer database jobs | minor | A new COS record gets the maximum HP as its MP |
| [GS-220](GS-220.md) | SR_GameServer database jobs | minor | AQ_BindOptionWithItem binds two parameters to a statement with one marker |
| [GS-230](GS-230.md) | SR_GameServer database jobs | wrong | AQ_QuestDataManager always passes operation 0 to _quest_manage |
| [GS-311](GS-311.md) | SR_GameServer transactions | wrong | The training camp failure of a wait response loses the high byte of the error |
| [GS-312](GS-312.md) | SR_GameServer transactions | wrong | Game server transactions never time out |
| [GS-333](GS-333.md) | SR_GameServer open market | wrong | A partly failed receipt leaves goods marked as received |
| [GS-371](GS-371.md) | SR_GameServer trades | wrong | DealIt stops in the middle of a trade and keeps what it moved |
| [GS-373](GS-373.md) | SR_GameServer trades | wrong | A close by an object that is no side deletes the trade but not the trade state |
| [GS-382](GS-382.md) | SR_GameServer log builder | minor | The item log serial of some operations is the BOOL of IsTeleportGate |
| [GS-394](GS-394.md) | SR_GameServer movers | wrong | The destination mover compares angles without wrapping them |
| [GS-410](GS-410.md) | SR_GameServer skill objects | wrong | An area buff target in a far region keeps the buff |
| [GS-430](GS-430.md) | SR_GameServer items | minor | The silk pet rent time of the summoner item drops the seconds |
| [GS-450](GS-450.md) | SR_GameServer expendable items | minor | The potion recovery queues an HP potion at full HP, an MP potion only below the maximum |
| [GS-471](GS-471.md) | SR_GameServer reference data | wrong | The value list lookup checks the wrong index (last entry never returned, index 0 throws) |
| [GS-473](GS-473.md) | SR_GameServer expendable items | wrong | The BFI1 notice reads a byte past the data stream |
| [GS-490](GS-490.md) | SR_GameServer characters | wrong | Slot 316 returns inside the bit 1 block, so the position notice of a player is never sent |
| [GS-491](GS-491.md) | SR_GameServer characters | wrong | The turn-based party share stalls on a member that is not on this game server |
| [GS-510](GS-510.md) | SR_GameServer automatic commands | minor | The second handler call of Update tests only kind > 5, so kind 0 would call the request time (latent) |
| [GS-511](GS-511.md) | SR_GameServer automatic commands | wrong | A skill range of exactly 10 is not added to the command ranges |
| [GS-514](GS-514.md) | SR_GameServer character messages | wrong | The move answer compares the direction with the destination position |
| [GS-515](GS-515.md) | SR_GameServer character messages | wrong | The alliance chat text is not cut to 128 characters |
| [GS-516](GS-516.md) | SR_GameServer character messages | wrong | "@ResetQuestData" only calls the GM check; nothing is reset |
| [GS-550](GS-550.md) | SR_GameServer storage | wrong | FindItemByDBID returns the last item of the range when nothing matches |
| [GS-553](GS-553.md) | SR_GameServer objects | minor | CanBorrow (slot 51) tests the flag bit 0x8 that the reference loader never sets |
| [GS-590](GS-590.md) | SR_GameServer NPCs | wrong | Chat by proxy sends the BYTE arguments (kinds 4 / 5) as kind 3, a WORD |
| [GS-592](GS-592.md) | SR_GameServer NPCs | minor | The gacha log names the win reward's item after a lose |
| [GS-611](GS-611.md) | SR_GameServer reference data | minor | The gacha codes "LOSE" and "WIN" are tested as prefixes |
| [GS-631](GS-631.md) | SR_GameServer COS | wrong | A pet may give a picked item to a dead or far-away party member |
| [GS-671](GS-671.md) | SR_GameServer player | wrong | The camp buff list of the world entry counts other slots than its count |
| [GS-674](GS-674.md) | SR_GameServer player | wrong | Taking off a weapon swaps the base values of the parameters 35 and 36 |
| [GS-675](GS-675.md) | SR_GameServer player | wrong | An overflowing skill point gain sets the skill points to 0 |
| [GS-691](GS-691.md) | SR_GameServer player | minor | The level-up loop compares the row offset with 0x1B6, never reached |
| [GS-692](GS-692.md) | SR_GameServer player | minor | The type filter of the interaction NPC is half uninitialised |
| [GS-693](GS-693.md) | SR_GameServer player | wrong | The new guild ID of a player is stored without a dirty bit |
| [GS-694](GS-694.md) | SR_GameServer player | wrong | The failed package item job is read at the update offset of another job |
| [GS-695](GS-695.md) | SR_GameServer player | wrong | A changed nick name is not added to the name map |
| [GS-696](GS-696.md) | SR_GameServer player | wrong | The WORD of a package result is compared with two 32-bit codes |
| [GS-697](GS-697.md) | SR_GameServer player | wrong | The out-of-stock error of a package purchase is cut to a byte |
| [GS-712](GS-712.md) | SR_GameServer player | wrong | AddItem_EXT for a pet stacks the items in the player's inventory |
| [GS-732](GS-732.md) | SR_GameServer tokens | wrong | A token search that finds nothing keeps the stacks of the last search |
| [GS-733](GS-733.md) | SR_GameServer teleport | wrong | The cart distance of a teleport can come from an unset vector |
| [GS-734](GS-734.md) | SR_GameServer teleport | wrong | A refused instance world is answered with the error code 1 |
| [GS-736](GS-736.md) | SR_GameServer teleport | wrong | A spawn teleport checks the last link when none starts an instance world |
| [GS-771](GS-771.md) | SR_GameServer enchant | wrong | The magic stone assimilation always changes magic parameter 0 |
| [GS-772](GS-772.md) | SR_GameServer enchant | wrong | The magic stone assimilation can pick an attribute index past the item's attributes |
| [GS-773](GS-773.md) | SR_GameServer enchant | minor | The shield's PDStr / MDInt are logged without their fraction |
| [GS-774](GS-774.md) | SR_GameServer enchant | wrong | A magic assimilation is refused on an item whose parameters are full |
| [GS-792](GS-792.md) | SR_GameServer enchant | wrong | A weapon socket stone fits every item with TypeID4 3 .. 15 |
| [GS-793](GS-793.md) | SR_GameServer enchant | minor | The socket stone inserter reseeds the global random generator |
| [GS-813](GS-813.md) | SR_GameServer make-stuff | wrong | The equipment resolution request lets avatar items through |
| [GS-831](GS-831.md) | SR_GameServer teleport | minor | The relayed teleport also answers 0xB05A {2, 1} after posting 0x7CE6 |
| [GS-832](GS-832.md) | SR_GameServer stall | minor | A blocked stall visit is answered with 0xB0B1 instead of 0xB0B3 |
| [GS-833](GS-833.md) | SR_GameServer party | minor | A party invite refused by the party manager is answered with 0xB060 instead of 0xB062 |
| [GS-834](GS-834.md) | SR_GameServer guild | minor | Guild disband answers its first 3 refusals with the kick answer 0xB0F4 |
| [GS-850](GS-850.md) | SR_GameServer training camp | minor | Camp request 0xB471 answers the refusals of its check with 0xB470 |
| [GS-851](GS-851.md) | SR_GameServer training camp | minor | The camp leave refusal 0x6821 is answered with 0xB473 |
| [GS-872](GS-872.md) | SR_GameServer event daemon | minor | EDA_SpawnGObj writes the field at +0x270 as a BYTE but reads it as a DWORD |
| [GS-873](GS-873.md) | SR_GameServer storage | wrong | The cart range check of a specialty pick-up measures a zero vector and never fails |
| [GS-874](GS-874.md) | SR_GameServer storage | wrong | A dead or other-world party member can stay the receiver of a shared pick-up when last in the rotation |
| [GS-877](GS-877.md) | SR_GameServer storage | wrong | A failed 0x20 / 0x21 post rolls back the chest gold instead of the guild chest gold |
| [GS-890](GS-890.md) | SR_GameServer combat | minor | The player's slot 307 trade-state switch has no case for the open market search |
| [GS-894](GS-894.md) | SR_GameServer combat | minor | The COS refuses an out-of-sight target without writing the error code |
| [GS-930](GS-930.md) | SR_GameServer regions | wrong | CMsgBlock::SendToLayerPCs with layer 0xFFFF stops at the first layer without players |
| [GS-971](GS-971.md) | SR_GameServer AI | minor | AI::CTactics::GetWanderDirection uses the Z component of the owner's direction as its angle |
| [GS-991](GS-991.md) | SR_GameServer AI | wrong | AI action 9 tests GetHPGrade() >= 0, always true, so monsters never call for help |
| [GS-1031](GS-1031.md) | SR_GameServer AI navigation | wrong | CRefBlock::GetPortalPoints returns the current cell ID for an out-of-range cell instead of -1 |
| [GS-1050](GS-1050.md) | SR_GameServer AI | wrong | AI_GetDirectionSlot divides the angle by 180, so the slot is always 0 and places are handed out in a fixed order |
| [GS-1070](GS-1070.md) | SR_GameServer AI hive | minor | GetSlotValue: a random pick of 0 gives no spawn nest |
| [GS-1071](GS-1071.md) | SR_GameServer AI hive | minor | OnNestLeave clamps a pick % (n+1), so the last nest is chosen twice as often |
| [GS-1073](GS-1073.md) | SR_GameServer AI hive | wrong | UpdateSpawnRate divides by a MaxCount of 0 |
| [GS-1171](GS-1171.md) | SR_GameServer quest manager | crash | sub_580240 erases inside a ++ loop; erasing the last value steps past the end and throws out_of_range |
| [GS-1331](GS-1331.md) | SR_GameServer skills | wrong | The party test of the skill areas reads +0x1CB8 of characters that are not players |
| [GS-1333](GS-1333.md) | SR_GameServer skills | minor | The stun test of a shield is dead code: any shield keeps 'st' away |
| [GS-1334](GS-1334.md) | SR_GameServer skills | wrong | The attack rate of an area attack is divided by every target's parameter 57 in turn |
| [GS-1352](GS-1352.md) | SR_GameServer skills | minor | The MP drain of a 'dmgt' skill is capped by the target's HP instead of its MP |
| [GS-1354](GS-1354.md) | SR_GameServer skills | minor | A skill with 'reqn' and five used 'reqi' slots never passes the equipment check |
| [GS-1390](GS-1390.md) | SR_GameServer skills | minor | A mastery request for several levels charges all of them and raises the mastery by one |
| [GS-1391](GS-1391.md) | SR_GameServer skills | minor | A recovery status with both 'pmdg' and 'pmdp' never applies 'pmdp' (one shared flag) |
| [GS-1610](GS-1610.md) | SR_GameServer reference data | minor | The item option level lookup returns the rows of the nearest lower key (another level or item) for a key without rows |
| [GS-1730](GS-1730.md) | SR_GameServer guild | minor | The guild permission update leaks the list for the master when a pair names an unknown member |
| [GS-1734](GS-1734.md) | SR_GameServer guild war | wrong | The guild war kill notification writes an extra empty string before a name taken from the packet |
| [GS-1752](GS-1752.md) | SR_GameServer training camp | wrong | The save-up buff job gets the one-character result of _itoa_s instead of the converted RemainBuffPoint |
| [GS-1753](GS-1753.md) | SR_GameServer teleport | wrong | A refused 0x3833 teleport answer maps an entry result that holds a byte of the packet pointer to the error code |
| [GS-1770](GS-1770.md) | SR_GameServer server event | wrong | Re-registered ExpUPForPlayers rewards add uninitialised stack values as the exp / SP rates |
| [GS-1771](GS-1771.md) | SR_GameServer trade | minor | The thief / hunter monster pick never uses the level 1 band |
| [GS-1950](GS-1950.md) | SR_GameServer navigation | crash | The region manager's object value setter has its found / not found test inverted and writes through the end iterator |
| [GS-1970](GS-1970.md) | SR_GameServer navigation | wrong | The navmesh builder's triangle corner match joins all nine corner tests with "and" and only matches six equal values |
| [GS-2030](GS-2030.md) | SR_GameServer events | minor | Every event constructor allocates a new event script data object and leaks the previous one |
| [GS-2050](GS-2050.md) | SR_GameServer cool times | wrong | The world entry cool time packet counts every entry but writes only the entries with a record |
| [GS-2053](GS-2053.md) | SR_GameServer collection book | minor | Registering an item uses (and saves into) a theme object released after a failed Init |
| [GS-2071](GS-2071.md) | SR_GameServer triggers | crash | Events of a trigger that failed to load stay in the layer's event map |
| [GS-2074](GS-2074.md) | SR_GameServer siege | wrong | The fortress introduction is cached before its statement is posted |
| [GS-2075](GS-2075.md) | SR_GameServer siege | wrong | The saved fortress tax moves on when the tax statement could not be posted |
| [GS-2150](GS-2150.md) | SR_GameServer navmesh | wrong | A dungeon block's circles never stop a move without x extent (vertical line skipped) |
| [GS-2151](GS-2151.md) | SR_GameServer navmesh | minor | CJArchiveFm::Refill can leave fewer bytes buffered than the caller reads |
| [GS-2170](GS-2170.md) | SR_GameServer trigger | wrong | A layer's variable lookup swaps the "Layer" and "Trigger" scopes |
| [GS-2172](GS-2172.md) | SR_GameServer trigger | wrong | A game world's own variables are looked up by the scope string, not the name |
| [GS-2230](GS-2230.md) | SR_GameServer item | wrong | A set that falls below two items takes the bonus group of the set before it |
| [GS-2332](GS-2332.md) | SR_GameServer siege | wrong | The siege quest reward goes to the killer when the top attacker is offline |
| [GS-2333](GS-2333.md) | SR_GameServer event daemon | minor | The height step of the event daemon monster spawn has no effect |
| [GS-2352](GS-2352.md) | SR_GameServer siege | minor | A stone state with 0 damage is treated as missing |
| [GS-2430](GS-2430.md) | SR_GameServer quest scripts | wrong | QNO_WC_SOLDIER_SO_1 looks the chosen reward item up by the quest ID |
| [GS-2451](GS-2451.md) | SR_GameServer NavMesh_new | minor | NavMesh builder segment test misses collinear overlaps |
| [GS-2455](GS-2455.md) | SR_GameServer quest scripts | wrong | Quest reward choice looks up the item by the quest ID (find); the chosen item is not marked |
| [GS-2461](GS-2461.md) | SR_GameServer quest scripts | wrong | Quest start check uses a stale index for the "any quest done" list |
| [GS-2470](GS-2470.md) | SR_GameServer timed jobs | minor | Premium ticket start never removes the minute parameters |
| [GS-2471](GS-2471.md) | SR_GameServer game worlds | minor | Roc top layer data starts with uninitialised high DWORDs |
| [GS-2510](GS-2510.md) | SR_GameServer trijob | wrong | Contribution offset: decreases ignored, overflow past the cap adds twice |
| [GS-2590](GS-2590.md) | SR_GameServer guild | wrong | Hostile war list writes a bare DWORD 0 for an unknown other guild |
| [GS-2591](GS-2591.md) | SR_GameServer triggers | wrong | Hive kill condition keeps the spawn slot of the first layer for good |
| [GS-2690](GS-2690.md) | SR_GameServer rent items | minor | Rent meter time always takes the first value of the rent row |
| [GS-2730](GS-2730.md) | SR_GameServer shop | wrong | Goods list cached per _RefShop ID is shared between shop groups and emptied by any shop |
| [GS-2731](GS-2731.md) | SR_GameServer shop | wrong | Yearly stock period rebuilt with the day of the month as the hour |
| [GS-2732](GS-2732.md) | SR_GameServer shop | minor | Failed rent info frees the item record into table 0x34 and leaks the item copy |
| [GS-2733](GS-2733.md) | SR_GameServer shop | minor | Gold reason of a shop purchase has uninitialised upper bytes |
| [GS-2790](GS-2790.md) | SR_GameServer training camp | minor | Manager Clear / Reload empty the camp map without deleting the camps |
| [GS-2930](GS-2930.md) | SR_GameServer item drop | wrong | The magic options of an assigned monster drop all go into the same parameter slot |
| [GS-2931](GS-2931.md) | SR_GameServer schedule | minor | The running copy of an ended game schedule job deletes its own NULL instance and leaks |
| [GS-3070](GS-3070.md) | SR_GameServer instance world | wrong | The wicket deletes the instance world row with the world key DWORD as WorldID, so layered rows stay |
| [GS-3071](GS-3071.md) | SR_GameServer siege fortress | wrong | Any guild member without an alliance passes the owner check of the fortress dungeon answer |
| [GS-3072](GS-3072.md) | SR_GameServer Roc world | minor | The Tahomet Roc of the Roc front spawns with an uninitialised place WORD |
| [GS-3073](GS-3073.md) | SR_GameServer Roc world | minor | The Roc top escape notice indexes its minute table without a bound |
| [GS-3074](GS-3074.md) | SR_GameServer Roc world | minor | A non-spirit death in the Roc top writes the layer value RocTop_ |
| [GS-3670](GS-3670.md) | SR_GameServer quest script | crash | unknown quest IDs make the quest script functions use an argument as the quest pointer |
| [GS-3671](GS-3671.md) | SR_GameServer quest script | wrong | LuaGetQuestAchievementCount pushes the quest ID instead of the count |
| [GS-3673](GS-3673.md) | SR_GameServer quest | wrong | kind-9 missions are built but never pushed into m_vecMission |
| [GS-3674](GS-3674.md) | SR_GameServer quest | minor | the block mission NPC list (LuaInsertMissionNPC) is not emptied after the copy |
| [GS-3676](GS-3676.md) | SR_GameServer quest | minor | each CBasicQuest constructor re-registers the script functions and leaks the previous quest script data |
| [GS-3110](GS-3110.md) | SR_GameServer trigger | minor | a trigger bound twice to a game world leaks |
| [GS-3692](GS-3692.md) | SR_GameServer quest | wrong | the QEV_ALL_BASIC dialog missions list NPC_EU_POTION twice and miss NPC_WC_POTION |
| [GS-3131](GS-3131.md) | SR_GameServer monster drops | minor | an accessory skips MATTR_NOT_REPARABLE and draws one more item |
| [GS-3694](GS-3694.md) | SR_GameServer quest missions | minor | the catch-monster mission clears its done bit only for mission 0 |
| [GS-3695](GS-3695.md) | SR_GameServer quest missions | minor | the talisman mission tests bit 0 instead of its own bit |
| [GS-3711](GS-3711.md) | SR_GameServer quest scripts | wrong | QSP_ALL_POTION_2 takes the herbs but only dry-runs the potions |
| [GS-3712](GS-3712.md) | SR_GameServer quest scripts | minor | QSP_ALL_POTION_2 exchanges reward group 0, which is never loaded |
| [GS-3730](GS-3730.md) | SR_GameServer quest scripts | wrong | LuaSetStep reads the quest ID twice and stores it as the step |
| [GS-3731](GS-3731.md) | SR_GameServer quest scripts | minor | LuaQuestChk returns two results without pushing them |
| [GS-3311](GS-3311.md) | SR_GameServer skill | minor | The attack link tick clears the target ID of the first target block instead of the second |
| [GS-3312](GS-3312.md) | SR_GameServer skill | minor | The parasite spread reads the party (+0x1CB8) of a non-player caster |
| [GS-3750](GS-3750.md) | SR_GameServer quests | minor | QNO_RM_OLDWOMAN_2 switches the completion chat of the quest object for every player |
| [GS-3751](GS-3751.md) | SR_GameServer quests | wrong | The kind-11 time mission of QNO_RM_OLDWOMAN_2 is smaller than the mission handler reads |
| [GS-3752](GS-3752.md) | SR_GameServer quests | minor | QNO_EU_EASTEU_14_1 shows the "cannot pay" text of QNO_EU_IVY_1 |
| [GS-3753](GS-3753.md) | SR_GameServer quests | wrong | QNO_EU_IVY_1 closes its fetch menu at once |
| [GS-3754](GS-3754.md) | SR_GameServer quests | minor | QNO_EU_IVY_3 leaves the reward menu open without the proof item |
| [GS-3790](GS-3790.md) | SR_GameServer quests | minor | LuaGetInsDungeon stores the player object address in the quest data |
| [GS-3811](GS-3811.md) | SR_GameServer quests | wrong | LuaNpcMethodCanAchieveEvent gives the NPC a stack buffer address as its talk menu title |
| [GS-3813](GS-3813.md) | SR_GameServer quests | wrong | CQNO_CH_BIGMAN_1 page 3 tests a stale stack value, not the AddItem_EXT result |
| [GS-3372](GS-3372.md) | SR_GameServer siege | minor | The structure update answer sends an empty packet for an unknown value |
| [GS-3395](GS-3395.md) | SR_GameServer battle arena | minor | The arena registration indexes the open state table with the client's kind unchecked |
| [GS-3831](GS-3831.md) | SR_GameServer quest | crash | CQNO_CA_THIEF_2's full-inventory path writes page 150 into the mission handler vector (corrupts a handler pointer) |
| [GS-3850](GS-3850.md) | SR_GameServer quest | minor | CQNO_CA_GORIA_6's hand-in swaps the step and the seconds: the timer runs on and sends the time-over text |
| [GS-3851](GS-3851.md) | SR_GameServer quest | minor | CQNO_CA_GORIA_6's talk enters the pay path with a reward key or the item instead of both |
| [GS-3832](GS-3832.md) | SR_GameServer quest | wrong | CQNO_CA_WAREHOUSE_2's full-inventory path writes page 150 into the saved quest data and reads the NPC index from the handler object |
| [GS-3852](GS-3852.md) | SR_GameServer quest | minor | CQNO_TQ_BAEKRYOUNG_16's lost-COS slot (folded with BAEKRYOUNG_14) compares BAEKRYOUNG_14's COS name |
| [GS-3410](GS-3410.md) | SR_GameServer schedule | crash | the 0x34FE handler reads a NULL packet raw through CMassiveMsg::Read (unreachable) |
| [GS-3853](GS-3853.md) | SR_GameServer quest | minor | QEV_WINTER_EVENT_2009's talk shows the "not enough" page and goes on to the exchange (several menus) |
| [GS-3854](GS-3854.md) | SR_GameServer quest | minor | CQEV_PANDORA_BOX_100LV lists level 28 twice; the second monster is never used |
| [GS-3870](GS-3870.md) | SR_GameServer quest | minor | QNO_EU_HWAN_1_1 shows the "no job" text of QNO_CH_HWAN_1_1 |
| [GS-3871](GS-3871.md) | SR_GameServer quest | wrong | QNO_EU_HWAN_1_4_1 reacts to every item but the fetch item |
| [GS-3873](GS-3873.md) | SR_GameServer quest | minor | QNO_RM_SLAVE2_2 shows the text code SN_TALK_RM_SLAVE2_2_05 |
| [GS-3890](GS-3890.md) | SR_GameServer quest | minor | QNO_WC_POTION_4 accepts with the text of QNO_WC_POTION_3 |
| [GS-3650](GS-3650.md) | SR_GameServer navmesh | wrong | The dungeon mesh loader ignores the result of the dungeon file load |
| [GS-3652](GS-3652.md) | SR_GameServer navmesh | crash | The terrain loader dereferences a missing object instance |
| [GS-3891](GS-3891.md) | SR_GameServer quest | minor | QNO_KT_SMITH_2 checks the quest data of quest ID 42 when it reopens QNO_KT_SMITH_3 |
| [GS-3892](GS-3892.md) | SR_GameServer quest | minor | The Qin-Shi tomb treasure boxes skip the key check when FindEmptySlotNum gives 0 or 1 |
| [GS-4120](GS-4120.md) | SR_GameServer siege | minor | The forged item insert log passes the 64-bit character ID for one %d |
| [GS-3930](GS-3930.md) | SR_GameServer quest | wrong | QTUTORIAL2_EU_5 gives the step weapon twice on the accepted page |
| [GS-3970](GS-3970.md) | SR_GameServer quest | wrong | The TQ OnDeadForGeneral4 handlers attach the teleport inside the user loop |
| [GS-3972](GS-3972.md) | SR_GameServer quest | wrong | The TQ four-general OnUpdate keeps its all-dead flag in _MobKillTime |
| [GS-3974](GS-3974.md) | SR_GameServer quest | wrong | QNO_TQ_BAEKRYEOUNG_14 OnUpdate adds the elapsed time to the next sweep time |
| [GS-3975](GS-3975.md) | SR_GameServer quest | wrong | QNO_TQ_BAEKRYEOUNG_14 OnUpdate time-out messages the player once per user |
| [GS-3992](GS-3992.md) | SR_GameServer quest | wrong | QNO_TQ_BAEKRYOUNG_17 OnDeadForWhiteSnake counts the dungeon stage and attaches the teleport once per user |
| [GS-3993](GS-3993.md) | SR_GameServer quest | wrong | QNO_TQ_BAEKRYOUNG_17 OnUpdate takes the all-dead flag for a kill and moves the party on |
| [GS-3995](GS-3995.md) | SR_GameServer quest | wrong | The Hwan soldier OnUpdate end check stops at the first user that keeps the instance |
| [CL-0982](CL-0982.md) | sro_client CGWnd | hang / uninit-read | DispatchEnabledPhases recurses forever on a bare CGWnd and returns uninitialized on the disabled path |
| [CL-0985](CL-0985.md) | sro_client CBufRender | robustness/leak | BeginRendering/EndRendering ignore graphics failures and never roll back |
| [CL-0987](CL-0987.md) | sro_client CPartyRegDataMgr | minor | Destructor leaks the pooled CPartyRegData registration values (only ClearRegistrations deletes them) |
| [SMCCAS-008](SMCCAS-008.md) | SMC CAS | wrong | CAS opens a direct GM call on the shard selected when the answer arrives |
| [SMCMP-001](SMCMP-001.md) | SMC ModulePatch | - | La ventana devuelve `false` tras crearse |
| [SMCSC-002](SMCSC-002.md) | SMC ServerControl | medium | the suspected user request reuses a released message |
| [SMCSEC-004](SMCSEC-004.md) | SMC Security | wrong | Security's password change clears the account's name and organization |
| [SMCUD-004](SMCUD-004.md) | SMC SR_UserData | - | Lectura de una sola palabra de 64 bits en inventarios |
| [SMCUE-002](SMCUE-002.md) | SMC SR_UserEdit | - | Los campos PK truncan el número al ancho de destino |
| [SMCUE-014](SMCUE-014.md) | SMC SR_UserEdit | - | La experiencia de nivel se lee con 32 bits |
| [SMCUE-043](SMCUE-043.md) | SMC SR_UserEdit | - | Sin punto elegido, el cambio de posición usa el primero de la lista |
| [SMCUE-053](SMCUE-053.md) | SMC SR_UserEdit | - | El diálogo de HonorPoint acepta valores inválidos |
| [SMCUE-064](SMCUE-064.md) | SMC SR_UserEdit | - | Validación de Char Stat. |
| [SMCUL-002](SMCUL-002.md) | SMC SR_UserLog | - | Crear el plugin informa éxito aunque falle la ventana |
| [SMCUP-006](SMCUP-006.md) | SMC SR_UserPunishment | minor (leak, dead code) | SR_UserPunishment leaks a punishment template on an unreadable CSV line |
| [SMCUP-009](SMCUP-009.md) | SMC SR_UserPunishment | wrong | SR_UserPunishment puts the begin time of a punishment into the end time picker |
