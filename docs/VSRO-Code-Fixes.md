# VSRO server fixes

## Reference for future changes

Compare each server change against the corresponding original module in `D:\VSRO\FORK\OriginalModules` with Ghidra. Open the executable at its existing path and keep the original in that directory. Record its SHA-256, the relevant original addresses and instructions, and the behavior the replacement must preserve. Include any deliberate behavior difference and how it was verified.

This review used Ghidra 12.1.3 on `D:\VSRO\FORK\OriginalModules\SR_GameServer.exe`, SHA-256 `1FE778209F485870F420D81B936540DE5814CACC24A044C0B33E7AFCFDD43707`. The addresses in this report are the preferred virtual addresses of that PE image. Headless analysis read the original directly with `-readOnly` and discarded the import. The executable stayed at its original path, and its hash was unchanged after analysis. [Ghidra Headless Analyzer documentation](https://github.com/NationalSecurityAgency/ghidra/blob/master/Ghidra/RuntimeScripts/support/analyzeHeadlessREADME.md#-readonly)

## AgentServer

### Match the supplied reference's XTrap detection behavior

Two test clients repeatedly disconnected while AgentServer and the GameServers remained running. The AgentServer fatal log recorded `[For Xtrap] Hack Detect!!` for each affected account in the same second that packet capture showed a server-initiated TCP FIN. These occurrences were traced to the XTrap detection branch; they did not establish a storage request defect.

Ghidra read the supplied reference `AgentServer.exe` in place, SHA-256 `F20F725E62A5ECF9E3039794715FBDA5A0A26544C48DAA524171A5BC14CD538A`. In `XTrap_BroadcastStep1()` at `0x00404590`, the instruction at `0x004046E5` is an unconditional jump over detection logging and collection. The five bytes at `0x0040479B` are NOPs at the collected-user action site. The initially deployed rebuild instead retained the conditional result check and the collected-user disconnect call.

The existing build option `AGENT_XTRAP_DETECTION_OFF=1` (targets.py) selects the supplied reference's behavior. It suppresses detection logging, collection, and the resulting disconnects, as well as the reference's disabled suspect-report logging calls. XTrap DLL initialization, session initialization, challenge transmission, and response processing remain present. This is a compile-time option; there is no runtime configuration switch for it.

Build this variant with `build.cmd agent AGENT_XTRAP_DETECTION_OFF=1`; the changed define recompiles the AgentServer objects by itself. The repository's default build setting remains unchanged, so maintainers can choose the required variant explicitly.

A clean Windows x86 build from source revision `35e6c2ad` produced AgentServer SHA-256 `B6497226B33F62BF281E128098D6F118698B68ADA57CC868481FC42CE05185BF`. The build log records `/DAGENT_XTRAP_DETECTION_OFF` on all AgentServer application sources. Ghidra identified the rebuilt challenge routine at `0x0040C880` and verified that challenge sending remains while the detection-result branch and collected-user disconnect loop are absent. The seven other released modules retained their verified hashes.

The new image replaced AgentServer on the Main test host after a verified backup to `D:\CustomizedServerFiles\backups\agent-xtrap-off-b6497226\previous\AgentServer.exe`. The backup hash is `ADB7B524D3AB297052B1C74DBF29B5F6D103FA77528E831D75202575F5524E21`. SMC launched and started AgentServer body 108, the process listened on TCP 16005, and SMC reported all three GameServers and the other farm modules in service. Both test clients reconnected. The remaining duration of the existing capture is used to observe subsequent client behavior; a prolonged post-change XTrap retest is still in progress.

## SR_ShardManager

### Reference-table registration during startup

The rebuilt ShardManager stopped in `RegisterRefTables()` with `0xC0000005` and an attempt to execute address `0x00000000`. The GameServer hit the same registration path with `0xC0000096` at the `g_GameServer` data address. An earlier build reached CRT `terminate()` with `0x40000015`.

The repair removed the by-value sample record from `CTableKeeper::RegisterTable()` and obtained the table name from `T::s_TableInfo`. Registration no longer had to construct and destroy a temporary database record for error reporting. The shared files were `SilkroadOnline/Server/ServerCommon/TableKeeper.h` and `ShardDB.cpp` in commit `acf3ed03`. The current fork still has the by-value signature, so this historical workaround is distinct from the current Open Market branch.

### Billing manager during world initialization

ShardManager logged `local overlap job exception!! : CServerProcessOverlap`. A first-chance `0xC0000005` dump identified the billing URL assignment in `CMainProcess::InitGameWorld()`. The older repair created the manager before assigning the URL and started the worker only when `BILLING_SERVER_URL` was configured. This kept optional billing configuration from dereferencing a missing manager. `SilkroadOnline/Server/SR_ShardManager/MainProcess.cpp` changed in `acf3ed03`.

The current fork has a separate manager creation path in `SR_ShardManager/CgiCallForMuiltiFarmMgr.cpp`. Its world initializer still sets up the worker unconditionally after checking the manager pointer. Earlier guild-data dumps identified a separate missing manager in an older build. `g_GuildManager` was already created by the supplied newer source.

## SR_GameServer

### Siege Fortress world configuration

Startup logged `Failed to Create Siege Fortress Instance`, `Initialize Siege Fortress Manager Failed`, and `Failed To Init Local Data`. The enabled dungeon, world, gate parameters, and teleports were present in SQL. The world-configuration container kept one row per group, and the readers used incorrect name, value, and type offsets.

The repair retained all rows per group in a multimap, selected typed `RefGameWorldConfig` records by group, name, and type, and freed the rows during teardown. This preserved all four gate parameters and their links. `ServerCommon/ReferenceData.h`, `ServerCommon/ReferenceData.cpp`, and `SR_GameServer/GameTime.cpp` changed in `acf3ed03`. The current fork uses a multimap and corrected field offsets in a separate implementation.

### First game update divided by zero

A `0xC0000094` dump resolved to `GameTickStat_End()` after the first slow pass in `CGame::Update()`. The older startup fix gave the slow-pass, object-update, and message-dispatch monitors nonzero periods of 30 samples in `Game.cpp` (`acf3ed03`).

The current fork uses 100 samples for each monitor. Ghidra read the original initial values of 100 at `0x00C669C0`, `0x00C669DC`, and `0x00C669F8`. The current values therefore preserve the original averaging periods and avoid the divide-by-zero condition.

### Lua shutdown ownership

A shutdown `0xC0000005` occurred in `lua_close()` below `CNormalEvent::~CNormalEvent()`. The older fix cleared aliases to a closing Lua state, made repeated `Close()` calls safe, and closed a distinct main state during destruction. This avoided closing the same Lua state twice. `JMX_Library/BSLib/thread/ScriptState.cpp` and `ScriptState.h` changed in `acf3ed03`. The current tree had the direct `lua_close()` calls again; `CScriptState::Close()` now closes the state once and forgets it.

### Client session handoff

GameServer logged `Trying to switch session, Client <--> Agent SessionID is different! [JID: 1001]`. ShardManager then logged `CHANGE_CONTENT_SERVER_ACK() - agent returned error. session will be closed... [character >> error_code: 4]`. The runtime code had reused one field for the client session from the login packet and the AgentServer connection used for routing.

The repair kept the AgentServer connection at `GAME_USER_INFO + 0x0C` and the client session at `+ 0x10`. The switch handler compares the request to the client session and keeps the AgentServer connection for routing. `CmdSrcNet.h`, `Lobby.h`, `Lobby.cpp`, and `MainProcess.cpp` changed in `acf3ed03`. The current fork also separates the fields as `dwAgentServerSession` and `dwClientID`. The user confirmed that the test character entered the game after the earlier deployment.

### Silk billing signatures and the embedded key

The earlier server logged `Failed to getting silk data: received md5 string is invalid [recv: 0, gen: …]`, `Silk Data Loading Failed [JID: 1001]`, and `AQ Failed! Log out!! [AQType: 9]`. The rebuilt module used an empty default signing key. The original diagnostic labeled the third Silk value as `recv`, so the displayed `0` was the mileage value.

Ghidra confirmed the original Silk lookup at `0x006A1750`. It requests `billing_silkdatacall.asp` with the JID, verifies the MD5 of the dot-separated JID, Silk, gift Silk, mileage, and embedded signing key, and rejects a mismatched signature. The static key argument is passed at `0x006A19CE`. Earlier read-only checks matched the key reference to the IIS configuration and verified a live signed response.

The initial repair in `acf3ed03` loaded a protected `billing-signing-key.txt` and improved the rejection messages. The build-time integration in `bfd61feb` embedded the key and removed the runtime text-file path. For the current fork, the local build supplies the repository's `CGI_SILK_CONSTANTS` include from the billing ASP configuration, verifies the key in the built GameServer, and removes the temporary header. `SilkroadOnline/Server/ServerCommon/CgiCallForMuiltiFarmMgr.cpp` contains the signature verification.

### NPC observer lookup when buying an item

Buying a level 16 Staff in Constantinople hung the GameServer. The watchdog recorded `[Startup] endless loop or serious lag detected` and `[Shutdown] endless loop or serious lag detected`. A dump from the second purchase placed the game loop in `CGObjPC::StorageOp_BuyItem()` → `CGObjPC::FindInteractionNPC()` → `Map20_HasLowerBound()` → `std::_Tree::find()`, before payment or item creation.

`Map20_HasLowerBound()` treated the NPC publisher's `std::set<CObserver*>` as a `std::map`. The lookup could read the wrong end-of-tree marker and loop. The older repair looked up the player's relation in the typed observer set, returned `0x1C0D` for a missing relation or observer, and removed the unsafe helper from `GObjPC.cpp` and `GObjPC.h` (`d7614450`). The user confirmed that earlier purchase fix.

Ghidra confirmed the behavior in the reference GameServer. `0x004E72E4` obtains relation zero from the player. `0x004E72F1` calls the membership test on the NPC's relation manager. The membership routine adds `0x20` at `0x004DD5E1` to reach the observer set. This matches the current layout of `CGObjRelationMgr::m_Publisher` at `+0x18` and `CPublisher::m_setObservers` at `+0x08`. The original lookup at `0x0042A230` checks the pointer key at node offset `+0x0C`, uses the `+0x11` sentinel, and checks for an exact match. The caller returns success `1` for a member and `0x1C0D` for a missing entry. Other target lookup errors pass through.

Fork commit `d83aa9bc` applies the same typed membership check in `CGObjPC::FindInteractionNPC()` and removes the unused cast helper and declaration. A null player relation takes the same `0x1C0D` path as a missing observer. The target filter and the purchase, payment, and inventory code retain their existing behavior.

In the rebuilt GameServer, Ghidra found the NPC observer set at `NPC + 0x1C0` in the instruction at `0x004ADEFE`. The function tests the returned player relation at `0x004ADF04`, calls the pointer-set lookup at `0x004ADF17`, and returns `0x1C0D` at `0x004ADF3B`. The matching PDB identifies the lookup as a `std::_Tree` set implementation.

During the later farm retest, the AgentServer TCP watch confirmed that the AgentServer process exited. The Main GameServer watchdog also recorded repeated `EndlessLoop Check!!` warnings, and that GameServer later stopped. The other two GameServers remained running. The captured exception window yielded no dump for this incident. The earlier symbolic purchase hang dump and the new Ghidra review identify the observer defect independently of this later incident.

### Samarkand teleport stack corruption

The user disconnected after attempting to teleport to Samarkand. The Main `SR_GameServer.exe` stopped with `0xC0000409` at image offset `0x000B8FF6`. The matching PDB placed the failure at the `__security_check_cookie` return site in `CGObjPC::OnTeleportRequest()`. The AgentServer stayed up and logged `109:SR_GameServer is blind : 1 users are banned` after the GameServer connection closed.

Ghidra identified the original `GetPosInfo()` writer at `0x00485EB0`. It writes a 16-bit region ID and a packed three-float position, for a total of 14 bytes. The original caller at `0x004F30A4` provides enough stack space. The affected rewrite passed an eight-byte `WORD[4]`. In the failing build, the call at `0x004B8827` wrote beyond that buffer and overwrote the stack cookie.

Commit `786d1308` uses the existing packed `GOBJ_ENTRY_POINT` in `GObjPC.cpp` and reads its `wRegionID` field. The existing region comparison, teleport restrictions, and destination handling retain their behavior.

In the rebuilt GameServer, Ghidra confirmed the position call at `0x004B89C7` receives a stack record starting at `ESP + 0x9C`. Its full 14-byte output fits in the caller's local area before the exception registration at `ESP + 0xB0`.

### Summoned pets missing after reconnect

The Grey Wolf and the newly summoned Squirrel disappeared from the world and the pet UI after the test character reconnected. A read-only shard query found both summoner items linked to their existing COS records with state `3`. The eligible Squirrel still had rental time left. The items and saved pet records were intact.

Ghidra showed that `CGItemCOSSummoner::RefreshEngagedCOS()` calls the player's forwarding routine at `0x0049394B`. That routine at `0x00511EF0` calls `CGObjPC_COSManager::AddPetData()` at `0x004FBED0`. It queues the loaded pet record for `SpawnLoaded()` during world entry. The reconstructed item handler skipped this registration, leaving the summoner item active without a restored world object or its `0x30C8` owner packet.

Commit `698cc48f` restores that call in `GItemCOSSummoner.cpp`. It uses the existing restoration queue for engaged attack pets and engaged ability pets with time remaining. Existing expiration and inactive-pet handling still runs for the other records.

The clean build's call at `0x00467C1E` reaches `CGObjPC_COSManager::AddPetData()` at `0x004BFF90`. After deployment, a login with the test character received two `0x30C8` packets. The packets matched the Grey Wolf at inventory slot 39 (reference `6172`) and the eligible Squirrel at slot 24 (reference `9264`). The Open Market reply also succeeded and the connection stayed open for the full 18-second observation.

### Ghost Walk Phantom disconnect

The AgentServer watcher recorded a client connection closing during Ghost Walk Phantom. AgentServer and all three GameServer processes remained running. The test character's learned skill `1294` (`SKILL_CH_LIGHTNING_GYEONGGONG_B_09`) contains the `tele` parameter and uses the skill movement destination routine. The reference-data query and process checks were read-only.

Ghidra identified `SkillAction_CalcMoveDest()` at `0x005862E0` and `CRegionManagerBody::ResolveMove()` at `0x0098B300`. The caller builds two complete navigation records with cell and mesh pointers, a region at offset `+0x08`, and position at `+0x0C`. At `0x0058668B` and `0x00586690`, the original passes the bases of these records. The callee reads the region at `0x0098B30F` from its current-place argument plus `0x08`.

The fork passed pointers to the region members, shifting both records by eight bytes. The callee consequently interpreted coordinates as region and navigation data and could fault during command processing. That exception can reach the character command loop's `Disconnect(4)` handler. The process and TCP logs identify the disconnect, while a matching first-chance dump for this individual occurrence was unavailable.

Commit `85ae3b87` passes `&place` and `&dest` to the existing `ResolveMove()` implementation and corrects the misleading source comment. The record layout, range checks, skill costs, and navigation checks use the existing code.

Ghidra verified the corrected call at `0x00523D93` in the release image. The rebuilt GameServer was installed and brought into service on all three hosts. The test character entered the world, received both pet restoration packets and the Open Market reply, and remained connected for an 18-second observation. The Ghost Walk-specific retest remains pending.

### Event Guide acknowledgement for new characters


On the first login with a new character the client crashed immediately. The next login crashed after movement, and a later login worked. Ghidra confirmed `PUSH 0xB0EA` at `0x005168A5` in the original Event Guide handler at `0x00516870`.

The repair changed the acknowledgement for `0x70EA` from `0xB1EA` to `0xB0EA`. A success reply contains a status byte and the eight-byte guide mask. A missing `QEVENT_GUIDE` produces status `2` and error `0x5C01`. A successful update is merged into `QEVENT_GUIDE.QuestData1`. `Object/GObjPC_MsgHandler.cpp` and `GObjPC.h` changed in `a60e02f8`. The user confirmed the new-character retest. The current fork also sends `0xB0EA`.

### Open Market disconnect after world entry

The test character entered the world and sent the standard empty-payload `0x750E` Open Market list request. AgentServer closed the connection before any `0xB50E` reply. A matching GameServer first-chance dump showed a read access violation `0xC0000005` at address `0x00000008` in `SuspectUserManager_LogMsg()`, called from `CGObjPC::DispatchMsg()`. The logging manager pointer was null. The command loop caught the exception and disconnected the player with `Disconnect(4)` before market handling or the SQL query.

Ghidra established the original lifetime and dispatch sequence.

| Original address | Behavior |
| --- | --- |
| `0x005272A1` | The static initializer checks the singleton slot at `0x00D6A964` before registration. |
| `0x005272B7` | It stores the static manager at `0x00CD7D08` in the singleton slot before constructing the three map members. |
| `0x005273A5` | The destructor clears the singleton slot after destroying the three maps. |
| `0x0050EEFA` and `0x0050EF03` | The dispatcher loads that slot into `ECX` and calls the logger at `0x00527710` before looking up the packet handler. |
| `0x0051B690` | The Open Market list handler calls the market manager after packet dispatch reaches it. |

The initial repair in `042fb506` assigned the dispatch pointer in the constructor body and cleared it in the destructor body. The deployed farm passed the character login retest and returned `0xB50E` with `01 00`, a successful empty list. The connection stayed open for the full 17-second observation. The source review found that these assignments occur after map construction and before map destruction, respectively.

The Ghidra-based revision in `865496a2` uses `CSingletonT<CSuspectUserManager>::ms_pInstance` directly for `g_pSuspectUserManager`. The existing base constructor checks the slot and stores `this` before constructing the derived class's maps. The existing base destructor clears that slot after map teardown. There is one pointer for registration, packet logging, and teardown. The revision aligns the lifetime order and keeps the original packet dispatch and Open Market handling. The files are `GameWorldExtern.h` and `UserMsgDumpMgr.cpp`.

Ghidra also confirmed the sequence in the rebuilt GameServer. The store at `0x004E4247` sets slot `0x00A6B3E8` before the three constructor calls. The store at `0x004E4335` clears it after the three destructor calls. The dispatcher checks and reads that same slot at `0x004CD64C` and `0x004CD65A`, then calls the logger at `0x004CD663`.

## Build and release history

- Commit `588f4be6` adjusted the original x86 build of `SR_ShardManager.exe` and `SR_GameServer.exe` to link the application manifest as a resource. The PE files were checked for the embedded manifest. The current local release build applies the same resource technique in a build-only Makefile.
- The startup, NPC observer, Event Guide, and build-time Silk changes are recorded on the earlier `fix/shardmanager-gameserver-runtime` branch in `acf3ed03`, `588f4be6`, `d7614450`, `a60e02f8`, and `bfd61feb`. The current `fix/open-market-disconnect` branch is based on a newer source tree. Each fix above identifies the known differences between the two where they were checked.
- The initial farm Open Market deployment used the private source tree on `192.168.50.102`, `192.168.50.104`, and `192.168.50.105`. Its GameServer SHA-256 was `323601B6FB1BCFFAC62ED7B4BE82BC9402B3055FA4BFB6CE5A7E1676CA56D2D6`. Verified pre-change GameServer backups are under `D:\CustomizedServerFiles\backups\open-market-20261129` on each host.
- A clean Windows x86 build of fork commit `042fb506` produced all eight server modules in `D:\VSRO\FORK\Server-EXEs-042fb506`. The GameServer contained the embedded billing key. The release check covered PE format, manifest resources, static imports, and SHA-256 of the exported files.
- The deployment set in `D:\VSRO\FORK\Server-EXEs-865496a2` contains the clean rebuilt GameServer from `865496a2` and the seven hash-verified modules from `042fb506`. Only the GameServer sources changed between these commits. The corrected GameServer contains the embedded billing key and has SHA-256 `A24BF1E9B1AE3FEC3B719AC8A016786CA4FA63F4A79AD5B787C5F96381A0AB61`.
- The 30 November 2026 deployment replaced eight modules on Main (`192.168.50.102`) and `SR_GameServer.exe` plus `MachineManager.exe` on Node-1 (`192.168.50.104`) and Node-2 (`192.168.50.105`). Verified pre-deployment backups are in `D:\CustomizedServerFiles\backups\ghidra-open-market-865496a2\previous` on each host. The installed hashes and listener ports were verified. The shard came online, and the test character entered the world, received `0xB50E` with `01 00` after `0x750E`, and remained connected for the full 18-second observation.
- The shop observer follow-up rebuilt `SR_GameServer.exe` from `d83aa9bc` into `D:\VSRO\FORK\Server-EXEs-d83aa9bc` with SHA-256 `DD0DE76D572A7E1F30923849235DFA7858E904E2674D3E0832BFBECFB8FF17C3`. It was installed and brought into service on all three GameServer hosts. Verified pre-change EXEs are in `D:\CustomizedServerFiles\backups\shop-observer-d83aa9bc\previous`. The post-deployment runtime check covered the test character's world entry and the successful `0xB50E` Open Market reply with the connection open for 18 seconds. A new in-game staff purchase is the remaining purchase-specific retest.
- The teleport follow-up rebuilt `SR_GameServer.exe` from `786d1308` into `D:\VSRO\FORK\Server-EXEs-786d1308` with SHA-256 `D9DA1DE7D52EBEFD58AFAB6A49FA981ADDB4232F8D18C93386E9FE4B9283E167`. All three GameServers were installed, hash-checked, and brought into service. Verified previous EXEs are in `D:\CustomizedServerFiles\backups\gameserver-786d1308\previous`. The test character entered the world and received the Open Market reply during the runtime smoke test. A ten-minute AgentServer TCP and process watch was started for the Samarkand retest. Its log is `D:\CustomizedServerFiles\backups\gameserver-786d1308\agent-watch-20261130-011909.log` on Main.
- The pet restoration follow-up rebuilt `SR_GameServer.exe` from `698cc48f` into `D:\VSRO\FORK\Server-EXEs-698cc48f` with SHA-256 `93D10673DF2696AE86CD9B62E3F6616D17EA3E7791F8CCCB072E4546D0F22F9B`. All three GameServers were installed, hash-checked, and brought into service. Verified previous EXEs are in `D:\CustomizedServerFiles\backups\gameserver-698cc48f\previous` on each host.
- The skill movement follow-up rebuilt `SR_GameServer.exe` from `85ae3b87` into `D:\VSRO\FORK\Server-EXEs-85ae3b87` with SHA-256 `A2753E48ED0D5115FC4899CEC09FE088C061C25058848FE49C91C8EFBB21A345`. Verified previous EXEs are in `D:\CustomizedServerFiles\backups\gameserver-85ae3b87\previous`. The fresh AgentServer watcher writes to `D:\CustomizedServerFiles\backups\gameserver-85ae3b87\agent-watch-20261130-020950.log` on Main.
