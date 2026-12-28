# The port's own words in other languages

The game's own texts come from your disc. What the port adds to them - the settings, the save states, the maps' legends, the messages - is written in English in the source, and
here in French, German, Italian and Spanish: one text file for each. You can correct them without knowing how to program.

Which language you see goes by the disc: with a French disc the port speaks French. With an American disc and a European one beside it, it is what the setting "Language" says.
Only the boxes that tell why the game cannot start come before any disc is read. They go by the language of your computer.

`setup-french.txt` and the three beside it are for Setup, which builds the game, and for the app for Android. They go by the language of the computer or the phone.

## To correct something

Open the file (on GitHub: the pencil), change the line behind `fr:`, `de:`, `it:` or `es:`, and send it as a pull request. Nothing else is needed. An issue with the old line and
a better one is just as welcome. The files were not written by native speakers, so do not hesitate.

A text looks like this:

    # the row of a setting
    room 18
    en: Picture size
    de: Bildgröße

- **`en:`** is the English in the source, and how the port finds the text. Leave it as it is: with another letter in it the translation is not found. A word in brackets at its end,
  as in `Next (level)`, tells two texts apart that are the same in English. It is not shown.
- **`room`** is how many letters fit there: `18`, or `38 x 2` for two lines of 38. The port breaks the lines itself, between words. A text
  without it has enough: in most cases it is for a box of the system.
- **`#`** at the start of a line is a remark for you: where the text stands, or what follows on it.
- **`==`** says where the texts under it are.

The head of each file has its glossary, so that one thing has one word everywhere. Words marked "(disc)" are the ones that the game itself uses in that language. If you
change a word there, change it in the whole file.

## What has to stay

- `%d`, `%s`, `%02d` and so on are filled in by the port, with a number or a name. They have to be there, in the same order. If your language needs another order, say so in an
  issue: the text then needs another shape in the source.
- `#` inside a text is the picture of a button.
- `\n` is a new line, and `{3}` and `{1}` switch the game's colours: between them the letters are yellow.
- Names stay names: Holmcross, RetroAchievements, ARM, Gella, Hardcore.
- The letters have to be in the game's font. These are:
  `Ç ü é â ä à ç ê ë è ï î ì Ä É ô ö ò û ù Ö Ü á í ó ú ñ Ñ ¿ ¡ « » Á Â À Ê Ë È Í Î Ï Ì Ó ß Ô Ò Ú Û Ù`, and those of a typewriter. There is no `œ`, no `’` and no `…`:
  write `oe`, `'` and `...`, or take another word. This is so for the game only: in the files `setup-*.txt` every letter is good.

A line with nothing behind `de:` is a text that is still missing. The port shows it in English.

## How it is checked

The build stops when a sign is missing or a letter is not in the font, and says in which line. Whether everything fits says

    python3 port/tests/ownwords.py files

and for the files `setup-*.txt`

    python3 port/tests/setup_words.py

which need neither a disc nor a build: they count each text against its room, and tell which texts are new in the source and missing here. To see your words in the game, build the
port and start it with your disc, or with any disc and `--own-language=german`. With an American disc the letters have no accents then, for its font has none.

## Another language

The game's texts come in these four only. A fifth file would need a letter of its own for `de:` in `port/tools/words.c`, a place in the list in `port/sys/portwords.h`, and letters that
the font has; the last is the hard part for anything but Western Europe.
