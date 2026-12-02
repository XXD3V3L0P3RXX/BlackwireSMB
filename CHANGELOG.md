# Changelog

Changes are grouped by published preview. A build pass, initial menu and controllable gameplay are recorded separately in [testing](docs/TESTING.md).

## Unreleased — firmware 11.60 support, folder picker and several shares

- Accept the firmware releases that exist (10.60–13.60, matched on major.minor) for the idle and game-stop checks instead of the single 13.00 build. The per-record process checks are unchanged, so a console with a different process-record layout is still refused.
- Remove the reader's own-process `_exit` after a failed PS5-icon startup. A title may not issue `SYS_exit` itself; the kernel answered with SIGSYS (CE-108255-1). The reader now shows its notification and fails `module_start`.
- Replace an earlier reader image in an owned game copy when it is recognisably this project's reader (fake-signed SELF or SCE PRX that carries the reader's private input path), through the existing journaled upgrade. Images that only an FTP readback has seen never match a pin, because the console FTP server returns the decrypted ELF.
- Complete a game copy's private `fakelib2` that an interrupted install left short: only absent members are created after every present member verifies; a damaged member is reported and nothing is added beside it.
- Register a title again when Blackwire's own committed registration has disappeared from the PS5 entirely (app directory and title row absent twice). The verified absence is recorded on the old owner first; nothing is uninstalled or removed.
- Stop waiting for ShadowMount as soon as its own log reports the per-title retry limit, with a message that tells the user to restart ShadowMount or the PS5. Report progress every 5 s while waiting.
- Choose games folders inside a share with a folder picker, keep up to eight connections with up to four folders each, and close the sheet after a successful import.
- `tools/build.py --build-id` labels a local build in `/health`.

Hardware: a PS5 on firmware 11.60 (`0x11600005`) prepared Split Fiction, finished setup and started it with Play from the Blackwire page. Starting from the PS5 icon still runs out of its 20 s window while the game is in the foreground, and streamed loading is slow from a hard-drive pool; neither is solved here.

## v0.3.0-beta.3 — automatic Media setup and preparation repairs

- Publish the exact manually loaded normal **Blackwire.elf**, build ID `blackwire-v0.3.0-beta.3`; use the same filename for the direct download and single Payload Manager entry.
- Automatically set up/verify the Media shortcut after resident startup without saved SMB settings, a helper ELF or a PC command. Retain confirmed-idle, app-inventory and registration readback checks; no automatic replay after an uncertain platform result.
- Repair initial discovery ordering and failed-constructor callback-owner retention. Check source/registration ownership before copying and preserve valid retained compressed preparations during refresh/reload.
- Preserve source Ampr and supported `fakelib`/`fakelib2` companions separately from the embedded reader. Recognize supported PlayGo modules; refuse unknown or changed files.
- Improve setup step-7/8 registration and directory error reporting. Recover independently confirmed completed removals without repeating platform Uninstall; protect conflicting existing installations and uncertain outcomes.
- Add a bounded 128 KiB compressed metadata read window, reduce redundant preparation checks and use the existing 256 KiB final-copy buffer. Bound lifecycle-tag lookup without caching idle authority; keep the 64 MiB payload-cache budget.
- Distinguish missing SMB shares, unreadable catalog directories and unreadable individual images; report the failing share/stage/operation while preserving saved settings on failure.
- Remove the broken top-right Close browser button; retain Circle, dialog Back controls, Refresh and running-game warnings.
- Disable private startup tracing, launch timers and verbose Send diagnostics in the normal release. Keep on-screen errors and the optional read-only PC summary collector.
- Document separate and flat compressed-share layouts, matching companion files, both Windows permission layers and the normal Payload Manager upgrade/clean-reset workflow.

The exact ELF passed the 146-command normal SDK build, focused host checks and 92 UI tests. The user manually prepared two extracted games and reached menus/setup screens, and uninstalled one. Automatic Media registration reported verified, with physical tile visibility/opening and controllable gameplay still unconfirmed for this exact artifact. Earlier private Alan Wake 2 copy-phase timing improved by about 73%; it is not a current-artifact, whole-Send or gameplay benchmark. Earlier poweroffs and the reporter's 10.01 failures remain unqualified. See [current results](docs/TESTING.md#v030-beta3).

<details>
<summary>Earlier development measurements and per-artifact checks</summary>

## Unreleased â€” verification in progress

- Schedule automatic Media shortcut setup once after the ordinary ELF startup, without requiring SMB configuration, a PC command or a separate helper. One worker waits for confirmed idle status within a bounded startup window, then reuses the guarded public-SDK setup and readback; an existing registered shortcut skips installation. Focused current-source host regressions and the normal SDK build passed; automatic registration and Media visibility await console verification. The earlier explicit setup proof is separate.
- Request initial discovery only after both service guards are attached and before background registration observations. Retain the generic constructor behavior and make no automatic retry of a refused startup request.
- Preserve a failed constructor's callback owner and remaining dependencies when their release cannot be confirmed, instead of freeing storage that installed callbacks may still use.
- Distinguish the three post-unmount refusal domains: registration before source checks, source checks, and registration after source checks. Keep the same checks, ordering and platform-mutation limits; no automatic Uninstall retry is added.

Focused host checks pass; new full normal-build and console qualification are pending. These are reproduced ordering/lifetime repairs and clearer refusals, not an established repair for the earlier poweroff or intermittent Uninstall Unknown. See [current evidence](docs/TESTING.md#unreleased-startup-ordering-and-owner-lifetime).

A later private parser-only profile on the recorded 13.00-family console reduced the same compressed Alan Wake 2 copy phase from **151.772 to 40.328 seconds** (73.4% less time), with identical observation and I/O counts. Fresh two-share setup, Ready and four module-hash/permission checks passed. The exact baseline file reader was retained after a separate unlocked-stdio experiment failed setup and was rejected. This is a diagnostic phase comparison, not network throughput, whole-Send speed or gameplay qualification. That private test later retained an Uninstall Unknown. A diagnostic follow-up then completed two normal removals, Restore and a second Send; its copy phases took 41.006 and 41.600 seconds, approximately 73% less than the private baseline. Each removal deleted all 259 entries with exactly one unmount, manual-source removal and platform Uninstall, without a new leaf failure event. The earlier failure was not reproduced or repaired. Full qualification of a normal build remains pending, so publication stays on hold. See the [profile record](docs/TESTING.md#unreleased-parser-only-preparation-profile).

- Speed up bounded lifecycle tag discovery while preserving tag priority, strict handoff/event folding and every fresh idle observation. Do not cache idle authority or use the rejected unlocked-stdio shortcut.

The exact-removal repair passed all 59 host suites, 67 outer host commands, 146 normal SDK commands and 61 packaged-input checks. Its clean Payload Manager console test passed extracted preparation, safe refusal of a conflicting compressed copy, normal Uninstall, compressed preparation, normal Play/Close, Restore and a second Send. All three normal removals finished Done and were independently verified; the resident, canonical ELF and test data were then removed. Running process status was observed, but the game screen and gameplay were not verified. Preparation remained slower than the earlier recorded candidate, so this build is still held; earlier c47 speed measurements do not qualify it.

- Recover a retained uncertain Uninstall from its exact, independently verified completed ownership event. A completed marker is a discovery input, never enough to declare removal: recheck the original owner, full Removed identity and operation, app/database/manual/source absence, current control and fresh removal capability before publishing Done. Never repeat the platform Uninstall.
- Keep valid completed history from another generation from vetoing this recovery, bound expensive current-operation checks independently of ledger entry count, and clear the obsolete failure reason only after confirmed Done.
- Check fresh registration ownership before creating a Send job or copying files. An already owned copy of the same title from another source must be uninstalled normally before switching sources. Same-source retained preparation and independently completed cleanup remain eligible for their normal checks. Early Send refusals distinguish pending cleanup from ownership that could not be verified; neither starts a copy or repeats registration.
- Stop offering **Remove startup files only** when an existing Blackwire owner or unverified ownership inventory would make its action guard refuse. Details distinguishes an unconfirmed registration observation or release from ordinary unverified ownership and advises refreshing status. Keep the actual deletion guards unchanged and preserve existing copies.
- Report the first failing preparation check and its same-call idle reason, including the first or second idle observation and a known error number. Missing, unreadable or unmatched lifecycle history is a refusal, not proof that a game is running.
- Refuse incomplete lifecycle-log records and unsuccessful log closes. A secondary close failure no longer hides the first read, parse or busy-history failure.
- Keep pending same-application handoffs busy and track the replacement PID instead of treating the first process exit as an idle console. Recognize stock PPSA, CUSA, LAPY and FAKE lifecycle records, and refuse malformed or ambiguous handoff chains. A matched finalizing record remains a logical log endpoint, not proof of completed ShadowMount cleanup or a live process census.
- Carry only the exact recognized ownership refusal messages through the normal browser action route. Preserve generic and uncertain handling for other replies without forwarding arbitrary backend text.
- Keep the username draft during an accepted connection check. Correcting a failed secondary-share check can reuse the saved sign-in for the same PC and account; passwords still clear, and changing the PC or account still prevents reuse.
- Keep inactive, completed Send history from blocking Play after a library refresh when the exact current catalog entry allows launch. Historical byte-verification flags remain unchanged; startup files are checked again before launch.
- Publish verified temporary-file bodies using the existing 256 KiB buffer. Recheck the exact held parent, temporary file and newly created final file after callbacks before every final write or retry. Source-consumer and generic-control writes keep their 64 KiB limits; complete hashes, readback and synchronization remain. The normal one-title A/B/A comparison is recorded below.
- Reduce duplicate preparation checks inside each native LOCAL write attempt. Every write and retry still refreshes the full current-operation authority and checks its held parent after callbacks; staged copying, source checks, hashes, readback and synchronization remain. Host callback counts are lower; a PS5 elapsed-time improvement is not yet established.
- Preserve a validated compressed preparation when reloading or refreshing the library. Keep the sealed projection on its current inspection path instead of sending it through a legacy-only hint; reloading metadata still does not grant verified startup bytes or launch authority.
- Preserve an independently detected upgrade requirement on an older compressed preparation when the legacy hint reports no additional change.
- Show ordinary removal guidance in Details instead of the internal confirmation and metadata-status codes. Blocked removal reasons remain visible.
- Keep the reason for a refused Uninstall visible in Details. Add a separate **Remove startup files only** action for a verified Blackwire preparation when an existing console registration prevents ordinary Uninstall. This action preserves that existing installation and does not mark the PC source Removed.
- Refuse startup-only removal when an earlier relevant cleanup remains unfinished, including after a resident restart. Check mount links across the app directory so another title's leftover app cannot retain a link into the startup copy or its private preparation record. Completed older cleanup and unrelated valid app links remain eligible for their normal checks.
- Distinguish registration database observations from missing or conflicting app metadata at setup step 8. Preserve the ownership refusal instead of treating an unknown registration as absent.
- Report the failing SMB share and connection, catalog, source-validation or artwork stage in the setup form. Failed checks preserve saved settings.
- Include authoritative compressed-image counts and each item's admission error, stage and namespace observations in the read-only PC diagnostic summary. Keep credentials, tokens and source bindings excluded; missing values remain distinct from zero.
- Distinguish a refused SMB sign-in/share connection from a connected share whose exact game image cannot be read. Report the image path, failing operation and available transport result; directory listing alone does not prove file Read access.
- Use a bounded 128 KiB read window for compressed-image metadata. Source-generation and cancellation checks remain active, and requests of at least 64 KiB bypass the window. A five-image PC SMB comparison reduced metadata read requests from 1,790 to 56; one same-PC timing changed from 0.386 to 0.206 seconds. These are not PS5 loading or preparation benchmarks.
- Preserve and verify a game's original Ampr module against its prepared source receipt while installing Blackwire's embedded reader separately. Use a distinct local-only verification path for uninstalling owned preparations.
- Preserve source `fakelib`/`fakelib2` precedence, including an empty preferred directory. Keep source companion files separate from Blackwire's reader and private launch inputs, with source-bound hashes checked throughout preparation, launch and removal.
- Allow normal removal of a verified older partial preparation containing source-owned `fakelib2` files. Unrelated or changed files still refuse removal.
- Keep an existing supported legacy `fakelib` preparation eligible for its normal verification checks. Only conflicting or unsupported companion layouts request a fresh preparation.
- Release an unused launch reservation after a definite refusal before any private input file is created. Preserve existing files and avoid falsely blocking subsequent actions; partial writes and uncertain closes remain blocked.
- Recognize the exact official PlayGo 0.4 log and no-log modules alongside the supported newer artifacts.
- Keep ordinary Ready checks local so refreshing a prepared library does not add an SMB reconnect for every game.
- Remove the top-right **Close browser** button. Preserve Circle and dialog Back controls.
- Make startup tracing, launch timing and verbose setup logging explicit private diagnostic build options. Ordinary builds retain user-facing errors.

An old/new/old normal-build Alan Wake 2 comparison using the earlier `c47da742â€¦` candidate observed 26â€“28% less copy/verification time and 11â€“12% less total preparation time for one exact compressed source. Fresh setup, retained Refresh/Play, visible Continue, Close and Uninstall passed; all controlled console test data were then removed. Registration time, gameplay loading, the latest source changes and other environments are not qualified by this result.

The earlier `c47da742â€¦` publication-copy candidate passed all 54 host suites, 62 host commands and 146 SDK commands with matching frozen source snapshots and private diagnostics excluded from its packaged ELF. Its clean Payload Manager tests passed fresh compressed Alan Wake 2 preparation, Uninstall/Restore/new Send, retained readiness after a same-build resident restart, Refresh and repeat launch/Close. A fresh extracted-folder installation also passed preparation, four actual module-hash checks, initial launch, Close and Uninstall. Failed-share correction and nonfatal invalid-image rejection/recovery passed. Launches visibly reached Game Saving/Continue; controllable gameplay remains unverified. The PC-only collector update separately passes seven tests and genuine Claude/Fable review; it does not change that packaged ELF.

These are historical development records; their earlier publication holds and hardware limits apply to the named artifacts, not to the availability of beta.3. Normal removal and source switching passed the recorded console sequence; recovery from an actual hardware Unknown, gameplay and preparation speed on a newly qualified normal build remain unqualified. The earlier console access loss and the original trigger of the late ownership-confirmation failure remain unexplained; the controlled transient-check reproduction does not establish either cause. See [exact-removal recovery evidence](docs/TESTING.md#unreleased-exact-removal-recovery), [ownership and idle-admission checks](docs/TESTING.md#unreleased-ownership-and-idle-admission-follow-up), and the [qualification limits](docs/REQUIREMENTS.md).

</details>

## v0.3.0-beta.2 â€” connection settings recovery

- Read and publish saved connection settings before startup library discovery. A slow scan no longer leaves a valid saved connection unreported and opens a blank, disabled setup form.
- Recover the browser's pending connection check when the resident restarts. Keep the draft, release the obsolete operation watch and offer **Reload settings status**. Require an explicit action before saving again; never replay the old request automatically.
- Add credential-free settings-file status and bounded diagnostics distinguishing settings-file checks, SMB connection, catalog parsing and artwork failures. Include selected setup fields in the optional read-only collector.
- Retain strict settings-file identity checks and the rule that a failed connection/library check does not replace saved settings. The file is `/data/blackwire/share.conf`; do not delete it to change residents.
- Preserve beta.1's reader, exFAT scope and self-contained installer. This is not a loading-speed claim or a native Dashboard release. The reporter's exact remaining failure still needs their status/log capture.

## v0.3.0-beta.1 â€” MkPFS exFAT and self-contained reader setup

- Publish the standalone test beta with bounded Send/setup diagnostics and [one-attempt test instructions](docs/BETA-TESTING.md). Keep existing preview downloads and the normal Payload Manager catalog unchanged.

- Remove setup step 7's hidden dependency on a particular `/data/shadowmount/fakelib` pack. Install and hash-check the reader embedded in Blackwire without opening or changing the global directory.
- Preserve qualified optional game companions and recognized legacy five-file private bundles. Retain strict refusal for unknown or altered files, path changes, expired authority and uncertain operation outcomes.
- Cover a missing-global fresh installation, retained readers, upgrades and ordinary removal. See [repair details and verification](docs/RUNTIME-BUNDLE-DEVELOPMENT.md).
- On the 13.00-family test console, normal removal of the old NFS test copy and fresh exFAT preparation passed. The new copy contains only the embedded reader, reaches its Continue screen and closes normally; the other five preparations and global pack are unchanged. This does not qualify the reporter's firmware 10.01 environment.

- Add read-only support for clean, single-FAT exFAT images with fully initialized contiguous allocations, including the default MkPFS 0.0.9 and 1.1.0 PFS/PFSC wrappers. FAT-linked contiguous files and NoFatChain files are both supported. Other layouts still refuse explicitly.
- Preserve Unicode filenames and validate boot/backup checksums, allocation bitmap, FAT chains, up-case table, entry-set/name checksums, directory cycles, overlapping allocations and duplicate names.
- Avoid repeatedly traversing unrelated files' FAT chains during path lookup. File-token size and the 64 MiB payload-cache budget are unchanged; the exFAT adapter has a fixed 128 KiB Unicode map and bounded metadata workspace.
- Add independent exFAT corruption fixtures and include PFS/exFAT streaming/cancellation regressions in ordinary host builds.
- This is development work, not a change to the existing release downloads or firmware qualification. Format discovery and step-7 installation are separate faults with separate checks. See [exFAT development](docs/EXFAT-DEVELOPMENT.md).

## Documentation update â€” October 24, 2026

- Make the tested 13.00-family firmware profile, runtime payload versions, operator-reported jailbreak chain and optional helper tools visible in the README. Keep unrecorded build/entry-point details explicit.
- Distinguish the latest ShadowMountPlus 1.7beta7 retest from the earlier 1.7-beta5fix1 baseline and state that 10.01 and other firmware profiles remain unverified.
- Explain the external runtime-library prerequisite and the missing-directory step-7 failure before the Send-files instructions. This documentation update does not change either ELF or claim to fix the separate missing-image discovery report.

## v0.2.0-preview.1-sendlog.1 â€” optional diagnostic

- Offer the unchanged working ELF and optional logging ELF together on one download page; no pull request or merge is required to use either.
- Add bounded Send/setup logs with setup stages, directory paths and error numbers.
- Provide installation, collection and rollback instructions plus an optional read-only summary collector.
- Preserve the v0.2.0-preview.1 game reader and normal download/catalog. No compatibility or speed fix is claimed.
- Fresh RE4 setup passed on the diagnostic; the reported step-7 failure remains unreproduced with our three-file flat-share test. See [diagnostics](docs/DIAGNOSTICS.md).

## v0.2.0-preview.1

### Added

- Streaming from supported unsigned contiguous D32 PFS, PFSC and one-file PFS wrappers, including the tested `.ffpfsc` images. The image stays on the SMB share; no PC decompression service is needed.
- Two SMB shares on the same server, using the same credentials, in one library. The second share is optional and both are checked before settings are saved.
- Covers read directly from validated compressed images, with bounded artwork caching.
- Refresh library beside the library filters, with scanning, completion and refusal messages.
- PS5 controller hints and controller navigation to library/header controls, while keeping PC keyboard controls in PC browsers.

### Fixed

- Known previous Blackwire reader versions can complete the guarded reader upgrade without recopying valid startup files. Unknown or altered readers remain refused.
- A completed Removed record for one source no longer blocks a different prepared copy solely because its title matches.
- An explicitly cancelled compressed read no longer permanently poisons the next request on the same valid source. Real identity, transport and decoder failures retain their refusal behavior.
- Disabled Send files and Refresh actions visibly name the running game that must be closed, including sessions adopted from the PS5 Games dashboard.
- Native Circle/Back at the library is no longer swallowed or trapped by synthetic root history entries. Circle was confirmed on PS5 for Details dismissal and return to the dashboard.

### Changed

- The existing 64 MiB payload cache uses an index instead of repeatedly scanning all cache slots.
- Adjacent PFSC blocks within a requested range are grouped into bounded reads of at most 256 KiB.
- Unchanged prepared compressed sources use bounded launch verification instead of rehashing every remote startup body on Play. Required local startup checks remain in place.
- Recommend launching Ready games from their ordinary PS5 Games icons. Blackwire and the SMB share must remain available.

### Known issues and scope

- The redundant Close browser button did not close the tested PS5 browser. Use Circle; removal of the button is planned for the next build.
- Supported compressed formats are limited; the file extension alone does not establish compatibility.
- GTA V and RE7 gameplay passed earlier compressed-reader tests. The current combined-library reader has initial-menu observations for both; full gameplay was not repeated for this exact package.
- A separate idle Game Compressor payload consumed about 96% of one CPU core. Stopping it was followed by clean comparison launches. CPU contention is a supported contributor to the earlier system-dialog failures; a sole cause or RAM exhaustion has not been established.
- Controlled PS5 load-time comparisons, broader firmware/game coverage, hardware compressed-copy Uninstall and interrupted-operation recovery remain open.

The binary is the tested `blackwire-two-sources-dev.11` artifact. This release updates documentation and packaging without rebuilding or changing that runtime. See [build provenance](docs/BUILD.md#current-preview-build-record).

## v0.1.0-preview.1

- Initial standalone web preview for streaming extracted folders from an SMB share.
- Startup-file preparation, sparse bulk-file placeholders, per-game reader setup and PS5 Games-icon registration.
- Direct Games-icon startup handoff while the Blackwire resident and share remain available.
- Revised library layout, game-card progress and repaired modal Back/outside-click controls.
- Guarded retained-file setup recovery and an explicit optional blue Blackwire Media shortcut setup action.
- Source, checksums, license notices and relinking material supplied with the preview.
