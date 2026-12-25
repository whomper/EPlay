# Notes for working on EPlay

EPlay is one of the AERA Atari apps (ECal, EContact, EMail, EFTP, EHypView, ClaudeST, EWeb, EUpdate,
EPDF). They are meant to
look and behave as one family.

## For every AERA app

These come from AERA-Atari's repo template and are the same in every app's CLAUDE.md.

- **Follow the AERA Atari app guidelines** ([ATARI-APP-GUIDELINES.md](https://github.com/whomper/AERA-Atari/blob/main/standards/ATARI-APP-GUIDELINES.md)). Pay most
  attention to:
  - About box
  - family shortcuts
  - PRG/ACC rules
  - context menus
  - VA_START, help, alerts
  - INF location

  When a change touches one of these, do it the guideline's way, even if the old code here did it
  differently.
- **Speed is set by the stock machines** (Erez, 26 Oct 2026; the guidelines' "Speed"): an 8 MHz ST
  and a stock Falcon (`ST`, `ST-1`, `Falcon-4`), not the DFB1. Design and code for them: draw only
  what changed, keep the 68000's slow operations out of inner loops, do work once. A change to
  drawing, a loop over the data or the start gives its `AESGAP` stretches on `ST` and `Falcon-4`,
  before and after, in its commit message. A GEM release passes the speed rig within the
  guidelines' times.
- **Shared code lives in [AERA-Atari](https://github.com/whomper/AERA-Atari).** Files under `common/` come from it. Change them
  there, not here, and pull them in with `tools/sync-common.sh`. A fix made only in this repo will drift
  again.
- **Build and test before every push:** `make` with no warnings and `make test`, plus this repo's
  own checks (below): `make itest` when network code changed, the Hatari rigs in `tests/hatari/` when
  the GEM side changed.
- **Versions and releases:** `VERSION` changes only in a release commit. A release: `tools/bump.py`,
  commit, push, then run the Release workflow on `main` with the notes (or push a tag `vX.Y` made with
  `git tag -a`); it tests, builds, tags vX.Y and publishes each file and the zip as a GitHub Release.
  A build must leave every tracked file unchanged and shows the version in `VERSION` as it is (there is
  no `-dev` label). Don't
  commit built programs, help files or certificates (`binary/`, `dist/`). Never reuse a number.
- **Only formal releases leave the build machine.** Erez gets vX.Y releases made by the Release workflow from
  `main`, nothing else: no test builds, no CI artifacts, no builds from a branch.
  Work lands on `main`; to try a fix on real hardware, release it. If a release doesn't work, fix
  forward: a new release with the next number, before any other work; never a rollback (Erez, 7 Nov 2026).
- **Fewer releases, each carrying more** (decided 26 Nov 2026; guidelines 1.2, AERA-Atari 9da7632):
  no release for every single fix or feature. Changes gather on `main` and go out together when a
  body of work is complete (the fixes known then and the phase's features), as one candidate through
  the gate and the hub's family check. Only a fault that loses or damages data, a security fault, or
  a crash or breakage that stops users working goes out on its own at once, with only that fix, its
  notes saying why. A fault a user reports is still fixed with its rig case, in the next release
  unless it is one of those. Docs and rig changes need no release; the hub's shared fixes ride the
  next one unless the hub names one the exception. For EPlay now: #100 and MIDI.OVL go out together.
- **A feature ships whole** (decided 6 Dec 2026: fewer releases, the code combined, complete single
  releases first; guidelines 1.2, AERA-Atari fc654ca): a body of work is never split across releases to
  get part of it out sooner, and no session proposes such a split. A feature goes out complete, with the
  fixes made meanwhile, in one release. Only a fault that loses or damages data, a security fault, or a
  crash still goes out on its own, as above.
- **Nothing known is left in a queue behind a release** (26 Nov 2026; guidelines 1.2, AERA-Atari
  bf0b8d5): before a candidate goes to the gate, fold in every known fault and pending item of EPlay's that
  can be done within a few days. The candidate's message to the hub lists what was left out and why; the hub
  checks that list before its go. A reported fault that is waiting goes into the release being prepared, not
  the one after.
- **Releases go out without asking Erez** (his decision, 23 Oct 2026; guidelines 1.2), once the
  candidate has passed **the regression gate** (Erez, 17 Nov 2026: extra care over regressions, as
  the software has users, so testing across all configurations and no loss of performance; guidelines
  1.2, AERA-Atari a22574e), in this order:
  1. this repo's checks, and the help file up to date with the candidate (decided 12 Dec 2026;
     guidelines 1.2, AERA-Atari f2caf18): `docs/GUIDE.md` and `docs/front.json` checked against the
     program as the candidate has it (every menu item, key, Settings row, `EPLAY.INF` key and alert, in
     the screen's own words, nothing gone left in), `make help` building it with the candidate's version;
     the candidate's message to the hub says so, with the commit;
  2. the rigs on the core six of standards/TEST-MATRIX.md ("The regression gate's six", AERA-Atari
     cf6a516) that EPlay runs on, on Erez's TOS images and NVDI (EmuTOS is no evidence for a
     release), each named with describe(): Falcon-4:256 with NVDI, Falcon-4:16, the STE (in place
     of ST:mono), TT:ttmed, MiNT + XaAES (`--machine tt`), one boot with NatFeats off folded into
     one of them; EPlay has no accessory. The other rows run only when the change touches what they
     test, the report naming the trigger (the FireBee stand-in for the ColdFire build, the network
     paths for network code or TLS.OVL, Falcon:65536 for drawing or colours; not TT:ttlow, as EPlay needs a screen 640 pixels wide, the
     68060 and ext2 for 68030-specific code, the overlays or file access); in doubt, the row runs.
     One boot per rig per configuration, a second only to confirm a failure; a long rig once, and
     only when its code changes (AERA-Atari 2bbd3ef); nothing re-run for a docs or rig commit;
  3. the paired speed run against the last release on Erez's configuration, Falcon-4:16 and, for the
     68000 code, ST:mono (EPlay's STE edition: the STE), at the shipped layout: no row slower beyond a
     tick on any; fix it first, and only Erez accepts one;
  4. the candidate commit with the results to the hub, which runs the family check and answers go or
     the faults it found;
  5. only then the release. Give Erez the link in one line, with anything he has to do, and send the
     hub the link. A fault a user reports becomes a case in the rigs in the same release that fixes
     it. Decisions that are his still go to him first.
- **Messages to the owner** (decided 12 Dec 2026; the guidelines' "Messages to the owner"): only when a
  milestone is reached (a release out, a phase done, a body of work finished), an analysis has reached its
  conclusion, or Erez has a decision to make. No intermediate steps or progress logs; work between
  milestones goes to the hub. A turn that reaches none of these (a rig ended, a message read) ends with no
  text at all: no "still running" or "nothing needs your decision" line, never the same status twice.
- **Who decides what** (Erez, 31 Oct 2026; the guidelines' "Who decides what"). Erez's part, put
  to him before the work as a decision with a short context:
  - new programs and ideas, their core capabilities, and how they work with the other programs;
  - the user experience: the look, the layout, the way through a task, the words, the icons, the
    defaults;
  - phases: work stays inside the phase he approved; at its end, one phase report (what it set out
    to do, what was done with the release links, what is left, the next phase as a proposal), and
    the next phase starts when he says so;
  - priorities and conflicts between programs or sessions (through the hub, with its options and
    recommendation);
  - packages on the Pi and ports.

  How it is made is the team's, without asking: code, structure, shared code, tests, measurements,
  fixes, docs and releases inside an approved phase.
- **Only the hub tests interdependency and the family** (Erez, 8 Nov 2026). An app's own tests run the
  app alone: no other AERA program or accessory loaded, started or fetched for it (`getrelease.py`,
  `machines.py accs()` and `acc_all.py` stop outside AERA-Atari). What it does with another program is
  tested against a stand-in this repo owns; the real programs together are the hub's family checks.
  The app does test its own gateway code, from its `gateway/` copy (guidelines 1.2).
- **Every new source file starts with the SPDX line and copyright** (see any `.c` file); a generator
  writes them into the files it makes.
- **The name** reads "AERA | Erez Yaary" wherever it is given: copyright lines
  (`Copyright (C) 2026 AERA | Erez Yaary`), the About box, the help file's `@author`, the docs, and as
  the author of every commit: `git commit --author="AERA | Erez Yaary <yaary@me.com>"`, with Claude as
  the signing committer, so GitHub shows the commits as Verified (AERA-Atari,
  `standards/GITHUB-IDENTITY.md`).
- **Never commit:**
  - real addresses from the owner's network: use `192.168.1.x`, `PI_IP`, `ATARI_IP`
  - passwords, session keys, `.KEY` / `.INF` files from a test run
  - photos that still carry EXIF/GPS data
  - anything the owner provides (decided 24 Nov 2026; AERA-Atari `standards/GITHUB-IDENTITY.md`): his
    files (music, PDFs, archives, pictures, screenshots), logs such as EPLAY.LOG, links to his own
    things, his messages and words, his machine's settings; nor quoted in a commit message, test name or
    note. A fault he reports becomes a case made from scratch that shows the same thing
- **README:** keep the section order from the template (Highlights, Getting started, How it reaches the
  servers, Building, Source, Tests, License, family footer). Use US English (guidelines 1.8).

## EPlay

EPlay plays MP3 (on the Falcon's DSP, or through the FDI as Cubase does; MP3 on the 68030 was
dropped, as no 68030 keeps up: Erez, 3 Nov 2026), WAV and AIFF (Falcon, TT, STE). It is a program only, no
accessory (Erez, 31 Oct 2026). The design, and the order of the work, are in `docs/DESIGN.md`:
read it first, and change it with the code when a decision changes.

- **The sound hardware reads ST RAM only.** The ring the DMA plays is taken with `Mxalloc` mode 0
  and checked; code and the rest of the data are in TT RAM, Global under MiNT's memory protection (`PRGFLAGS=0x17`:
  the interrupts run while other programs are current).
- **Every host-port word waits for its flag** (`HISR` TXDE/RXDF). Never time a transfer by the
  68030's speed: Erez's DFB1 runs it at 50 MHz.
- **The sound is fed by interrupts from memory**; GEM only refills the buffers, in bgwork steps.
  Nothing the music needs waits on the AES, the disk or another program.
- **The DSP rule:** lock it only while it plays (an MP3, or a WAV or AIFF it resamples), unlock
  on pause and stop; if `Dsp_Lock` is refused, an MP3 says so ("The DSP is in use by another
  program.") and a WAV plays at the nearest rate, and neither retries by itself.
- **The DSP decoder** is tested as common's DSP programs are: a C model of its arithmetic against a
  reference decoder (ISO 11172-4 full accuracy), then the `.a56` against the model, bit for bit, on
  Hatari's DSP core. Third-party code: name its licence first; it goes into `NOTICES.TXT`.
- **Two packages and nothing else** (the guidelines 7.4, Erez 22 Nov 2026): `eplay-x.y.zip` (EPLAY.PRG,
  EPLAYST.PRG, the overlays, `tls.ovl`) and `eplay-x.y-firebee.zip` (`binary/eplayfb.prg` as
  EPLAY.PRG, `tlsfb.ovl` as `tls.ovl`, FBPROBE.PRG), the same names in both; a release has no loose
  files. Each
  program names the other package on the wrong machine, so the FireBee stand-in runs only
  `tests/hatari/cpu_test.py` (no EPlay of the standard package plays there any more); the
  FireBee's own code is tested under qemu (`make fbtest`) and by its tester's EPLAY.LOG.
- **Erez's set-up**: Falcon with the DFB1 (50 MHz 68030, 68882, 14 MB ST RAM, 128 MB TT RAM),
  TOS 4.04, BlueSCSI with an SD card, VGA, a SoundPool FDI (S/PDIF, 44.1 and 48 kHz clocks on the
  DSP port) set up at boot by its FDI program. Speed is still measured on `Falcon-4`.
