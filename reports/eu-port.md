# The European discs and the port: an experiment

Asked: how much of an address list for the European disc fills itself, and what is the way to the port in French, German, Italian and
Spanish? Lane `port/104-eu-probe`, 2026-12-27. Only the English European disc (EN, SCES-00321) was at hand. All figures are counts;
nothing of either game's contents is here. Tools: `tools/dk make euaddr` (40 s; `tools/src/euaddr.c`, `tools/eunames.py`), `make eucheck`,
`make maps`.

## In short

- **The list nearly fills itself.** Of the 4548 names that the port needs and that can lie elsewhere, 4520 (99.4%) get an address.
  28 stay open. Every check against the disc's tables held after one flaw of the tool was mended.
- **The programs are the same game.** Struct layouts, table sizes and order are equal. Some 18 functions really behave differently.
- **For new languages route B is better:** the US game as it is, with only the language taken from the player's own French, German, ...
  disc. It keeps saves, states, mods, achievements and maps, needs one build, and can be tested today with the English European disc.
- **Not known without a French or German disc:** whether the texts of the maps pair one to one there. The tables of the programs very
  probably do (section 7).

## 1. How many names get an address

A witness is a relocation in a function of ours that, built with EU's compiler, is EU's code: there EU's code holds the address of our
name. "Pointer": a pointer in data that is found itself. "Between": the names on both sides have moved by the same distance. "Near": a
witness in the equal parts of a function that is not equal as a whole. Library functions are left out: the port has its own.

| what | program | names | code, 2 or more | code, 1 | pointer | between | near | bytes | open |
|---|---|---|---|---|---|---|---|---|---|
| data that our C uses | main | 980 | 408 | 347 | 4 | 169 | 45 | - | 7 |
| | boot | 99 | 41 | 22 | 3 | 16 | 13 | - | 4 |
| | opening | 130 | 61 | 45 | - | 12 | 9 | - | 3 |
| | ut0 | 85 | 29 | 35 | - | 3 | 13 | 1 | 4 |
| | cdef, 13 | 95 | 19 | 47 | - | 25 | 4 | - | - |
| | cdgd, 21 | 84 | 7 | 67 | - | 2 | 8 | - | - |
| | cdstg, 19 linked anew | 82 | 32 | 49 | - | 1 | - | - | - |
| the game's functions | main | 1650 | 780 | 735 | 71 | 10 | 51 | - | 3 |
| | boot | 72 | 22 | 44 | - | 1 | 5 | - | - |
| | opening | 113 | 40 | 66 | - | 3 | 4 | - | - |
| | ut0 | 47 | 10 | 24 | - | - | 12 | - | 1 |
| | cdef, 13 | 363 | 88 | 242 | 11 | - | 19 | - | 3 |
| | cdgd, 21 | 292 | 137 | 140 | - | 1 | 14 | - | - |
| | cdstg, 19 linked anew | 266 | 23 | 235 | - | 7 | - | - | 1 |
| places within other data | the 38 rebuilt | 135 | 8 | 118 | - | 4 | 3 | - | 2 |
| | cdstg, 19 linked anew | 55 | 43 | 11 | - | 1 | - | - | - |

The other 108 map programs are the same files: 2304 more names, all at their US address. For a function "code, 1" mostly means that its
own code is there. 170 variables and tables, 70 places within
others and 479 functions hang on one witness without a neighbour that moved as far.

**Open:** main `commonScripts`, `partyMenuChars`, `savedParty`, `aiRunRates`, `savedMap`, `statusPanelTimers`, `charStr`, `Menu_ReadChar`,
`Fld_RunEncounter`, `Btl_LightIdle`, and `Btl_FxRestore` and `Btl_FxCounterUp` (names of overlay code); boot `presentsBright`, `logoFade`,
`logoHalfHeight`, `charStr`; opening `op0Data`, `fileExts`, `charStr`; ut0 `Card_ForgetEvents`, `demoSaveName`, `saveName`, `cardAnswered`,
`D_801BF3F8`, `cardStep`; the unused `func_8017C690`, `func_8017C6AC`, `func_8017C700` of cdef00-02; cdstg104 `Map_StartFlierSource` (its
whole program moved by one distance, so it is known in fact). They want a look by hand, about an hour's work.

**Contradictions**: 67 names of all sorts have witnesses that disagree.
- Among functions that are EU's exactly there is one in main: `noPanels`, an empty list. EU gives every file an empty one of its own.
- The rest come from "near" pairs (two alike loads swapped; the majority settles it), from library functions with the same body, and
  from boot, whose logo code changed.
- **One flaw was found, by the check of section 5:** four spell commands with the same body but for what they call were each taken for the
  next one, with one witness and no contradiction; two more functions were 4 and 12 bytes off. Pointers that agree now win over a
  function's own code alone. So *a name with one witness is not safe before something else has looked at it*.

A second, independent key: the public WA1Tools (cebix, https://github.com/cebix/wa1tools) lists where the text tables and the font of each
release lie. Of the 40 places that it has for both US and EN, 34 begin at a name of ours: **34 of 34 agree** with our list. It
also gives `commonScripts`: 0x80019BAC.

## 2. Order and size of data

- **Tables and structs: no difference that matters.** A function that is EU's exactly has the same struct offsets, and of main's 1632 game
  functions with a counterpart 1367 are exact. The port can use one set of structs.
- **Order:** initialised data has the same order. The variables without a value are ordered anew (EU per file, US by the linker's own
  way), so every one needs its own address.
- **What has another size:** `fontGlyphs` (US four fonts of 96 letters, of which the game uses one; EU one font of 224: 0x1800 to 0x1000),
  strings by a few bytes, 0xBC bytes with six more texts for the card screens before `commonScripts`, boot's font and an extra logo picture, and ut0's
  `s16` statics (2 apart, not 4).
- `mapIface` lies at the same address with the same layout, as the 108 equal map programs prove.

## 3. What behaves differently

371 game functions are not EU's code word for word. All were sorted by machine (calls and constants), and some 55 of those with a
difference there were read. 354 call the same functions; 128 have the same constants too. Nearly all the others differ in how an address
is formed. Those are spellings (`reports/eucheck.md`). Real changes:

| what | where | change |
|---|---|---|
| picture | `Sys_Init`, `Gfx_InitScreen`, `Gfx_InitDisplay`, opening's `main` | PAL mode; the same picture, 24 lines lower in a height of 256. The game's own height of 232 stays |
| speed | - | **no constant for 50 Hz in timers, `VSync` or steps**: EU simply runs a sixth slower. Only waits in the scripts of some scenes are shorter |
| music | `Snd_Init` | the sequencer ticks at 50 instead of 60, to keep the tempo |
| text | `Menu_ReadChar`, `Menu_TypeText`, `Menu_DrawText`, `Menu_Printf` | a letter is one byte, 0x20 to 0xFF; the two-byte letters of Japanese are gone but for one use |
| font | none | `Menu_GetGlyph` is the same; the font is only longer |
| card screens | ut0 `Card_DrawSaveScreen`, `Card_DrawFileScreen`, `Card_OpenSaveScreen`, `Card_FileScreenFrame`, `Card_SaveScreenFrame`, `Card_Save` | texts centred by their length instead of pieces of a fixed width; other places; the cursor of the file screen passes over one place |
| logos | boot `Boot_LoadLogos`, `main` | one picture more |
| field | `Fld_StepEscape`, `Fld_SetupActor` | a constant 12 is 4; an actor's field with value 6 becomes 0 |
| buttons | none | `padActionMasks` is equal, `Sys_ReadPads` is exact |

The EU font has a picture for the accented letters, in the order of the old IBM set (é = 0x82). Its plain letters are drawn anew too:
2 of 96 are as in US.

## 4. Fixed addresses in the port's sources

92 places (69 addresses) in the program, 82 more in tests and tools. Of the 92:
- some 60 could each be a name from the list: `discfiles.c` (tables of items, skills, names), `lowersaves.c` and `startscreens.c` (ut0 and
  opening variables), `backdrops.c` (variables of map programs; equal in the 108, moved in the rest), `libgte.c` and `libsnd.c`
  (library tables, whose place in EU is less sure), `words.c` (start and size of the tables);
- the rest are bounds of memory and places where programs are loaded. Those are the same in EU.

## 5. Do the tables stand where the list says?

| table | entries | values equal | pointers where the list has their name | texts where texts belong |
|---|---|---|---|---|
| items: names, help, definitions | 256 each | yes, all 9216 bytes | yes | 512 of 512 |
| spells: names, help, definitions | 110, 64, 110 | yes | yes | 174 of 174 |
| ARMs and Fast Draws: names, definitions | 7, 8 and 33, 16 | yes | yes | 40 of 40 |
| enemy skills: names, commands, handlers | 214 each | yes | yes | 214 of 214 |
| monster names, place names | 256, 128 | - | yes | 384 of 384 |
| `charStarts`, `charLevels` | 3, 4 | yes | yes | - |
| script commands and operators | 41, 43 | yes | yes, all in the same order | - |
| handlers of items and spells | 256, 110 | yes | yes | - |

Over all of main's data that our C names and that has contents in the file: **437 of 446 tables are equal** (pointers counted by where they lead). The
other nine: the font, four with pointers to variables or overlays (all but one of those pointers lead where the list says), `runnerNames` (the extra texts behind it), and three rectangles of windows
(`startCharRects`, `cardAskRect`, `saveAskRect`), which really changed. The other 31 tables of rectangles are equal. Boot's list of disc
files: 51 of 51 names and kinds equal, in the same order.

## 6. The maps, US against English EU

`make maps` reads EU's 127 maps without a change to its code (it needs the 19 programs' moved addresses); each listing gives the
same bytes when assembled again, and no script leads nowhere.

- 108 maps are equal. In the other 19 **the number and the order of the texts are the same in every map**: 8693 texts in each.
- Text places that differ, counted at each use: 102 of 12328, of which 85 only in a wait. 17 have other words, none longer.
- Commands: 8 of the 19 have the same ones. In the 11 maps with scenes waits were shortened or left out, and a few fades have another speed; two
  of them (036, 104) have a few other lines too.
- A map's block is 0x15000 bytes. The US ones leave 0x27C0 (map 29) to well above; the middle one 0xA7C0.
- Texts stand within the scripts, so a longer one moves every address behind it.
- The map pictures are the same. Pictures that differ: in SY0/SY1 the menu's own font and a small picture, in UT0.BIN the card and
  name screens, in OP0.BIN the title, and the logos.

## 7. What is known of the French, German, Italian and Spanish discs

Not from a disc, but from the tables in WA1Tools, whose author had all of them (SCES-01171 to 01174). Its English part agrees with ours
wherever both have a figure, which makes the rest credible. **We have not seen those discs.**

| | US | EN | FR | DE | IT | ES |
|---|---|---|---|---|---|---|
| text tables of `WILDARMS.EXE` | 32 | 33 | 33 | 33 | 33 | 33 |
| texts in them | 1650 | 1656 | 1656 | 1656 | 1656 | 1656 |
| each table as many texts as in US | | yes | yes | yes | yes | yes |
| bytes of those texts | 19202 | 19274 | 20572 | 19816 | 19492 | 18852 |
| tables longer than in US | | 0 | 23 | 17 | 10 | 15 |
| the longest growth of a table | | 0% | 41% | 30% | 31% | 17% |
| letters in the font | 96 | 224 | 224 | 224 | 224 | 224 |

- So the tables pair by number. The six more are the card screens'.
- Data moves by another distance on each disc. Route A would need five lists.
- The map block has the same size on all, and the four maps with texts in their program have them at the same places.
- Its documentation **warns** that the texts of a map need not have the same numbers from release to release.
- The menu's own font (a picture in SY0) and the picture with the menu's labels are per language. The Spanish game uses a few letters that its font lacks.

## 8. Two routes to a language

**A.** The port plays the European disc itself, with that disc's address list. **B.** It plays the US disc, and takes texts, letters and
pictures with words from a second disc of the player's.

| | A: the European game | B: only the language |
|---|---|---|
| discs the player needs | one | two (US and theirs) |
| address lists | five, each made with that disc and the matching tools | none; where 33 tables, a font and a few pictures are on each disc |
| code to write | some 18 functions with a European form; PAL or not; the 60 fixed addresses; what else the four discs changed | pairing, drawing, fixed widths |
| builds | one per disc, since addresses are constants when it is linked. Setup builds on the player's machine, so that is possible, but every test counts five times | one |
| saves and states | another product code, and states of one disc are useless with the other | as now, also between languages |
| mods | those for the US disc do not fit; words need the language's own | US ones fit; a mod's words can go before the translation |
| RetroAchievements | the disc's sum and the addresses are others, so the US set does not work as it is | as now |
| the port's maps, marks, lists | need the list, and a check per disc | go on; they take a name through the same lookup |
| speed | must choose: 50 Hz as the disc, or 60 with its music and waits | as now |
| can be tested now | only in English, where a player gains nothing | the whole mechanism, with EN as the "language": 1656 texts, 8693 map texts, the new font |

**B is the better one.** What the player wants is the words, and all that B leaves alone is what A would break. Half of the mechanism is
there: `port/game/words.c` gives the text functions a changed, longer copy in the port's own memory, keeps the place in the script, and
leaves the game's memory, saves and states alone. It finds a text by its words; B finds it by its place. `modimage.c` already reads a
second disc of the player's.

What B has to solve:
1. **Pairing of maps.** By the order of the texts where counts agree; else by lining up the commands between them. A text that finds no partner stays
   English, and a count says how many.
2. **Letters.** For a copy from the other disc one byte is one letter, with that disc's font. The same for the menu's font, which is a
   picture in video memory.
3. **Fixed widths.** Some 27 calls draw a text ahead into video memory with a fixed number of letters (most of them in the card screens, where
   EU's own code was rewritten for that reason). Those need the port's own drawing. Other windows take a text as long as it is; whether
   it fits can only be seen with the real texts. EN's rectangles are no proof for French.
4. **Texts in the C.** Of 160 literals 30 are words; the others are patterns such as `%4d`. Most of the 30 have no partner in a table, so a
   small list by hand per language.
5. **Names that the player gives** go into the save. The letters on that screen should stay as in US at first, so saves stay readable for the
   original. Names not changed by the player are shown translated, as `IsRenamed` in `words.c` can already tell.
6. **The port's own menus** (some 590 texts) are English and on no disc. That is a wish of its own.

Is one program that chooses its list by the disc's sum realistic (the question behind A)? The list is; the choice at run time is not cheap,
since every global is a constant when it is linked. One build per disc is the way there.

## 9. Lanes for route B, in order

S: some hundred lines. M: like `words.c` with `modwords.c` (900 lines and tests). L: several times that.

| | lane | size | done when |
|---|---|---|---|
| 1 (done) | read a second disc: know the five by their program's name, read tables and scripts, pair them, and **print counts only** (`--check-language`) | M | EN pairs whole; a player with a French disc can send the counts |
| 2 (done) | texts by place through `words.c`, one-byte letters, the font | M | the game plays with EN's texts and letters; US pictures equal without it |
| 3 | menus: the menu's font, labels, windows, fixed widths, card screens | L | every window looked at |
| 4 | pictures (title, card and name screens) and the words in the C | S | |
| 5 (done with 2) | names in the port's own lists, maps and second screen; settings page | M | |
| 6 | each real disc: all counts, all windows, longest texts | M each | |

Lane 1 is worth doing alone and first: it settles the largest unknown for each language without anybody sending a disc or a text.

**The largest risk** is lane 6 turning into work by hand: maps whose scripts were changed for a language, and windows that are too narrow.
The first shows in lane 1, the second not before lane 3.

**What one French or German disc would settle:** whether map texts pair (count and order in 127 maps), whether scripts differ in more than
texts, what their programs changed beside EN's 18 functions (window places, widths), whether the font is one and the same for all, and
which pictures have words. Two of them would show whether the other two can be expected to be alike.

## 10. Not checked

- No French, German, Italian or Spanish disc was seen; section 7 is by hearsay from one source.
- Nothing was run: no European code or text has been in the port.
- Of the 371 functions that differ some 55 were read; the others are sorted by calls and constants only. What the two
  changes under "field" and the cursor's skipped place mean for a player was not looked into.
- Places of the library's own data in EU were not judged (the port does not need them, but for two files of `port/psyq`).
- That RetroAchievements has no set for a European disc was not looked up.
- Sizes of the lanes are estimates.
