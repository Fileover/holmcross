#!/bin/sh
# Puts Holmcross in the application menu, and so in Steam's list of programs under "Add a Non-Steam Game". SteamOS has
# a tool that adds it to the library at once. Run it again after moving this folder. It writes only one .desktop file.
#
# Before it was called Holmcross its entry was "Wild Arms", in wildarms.desktop. There is never a second entry beside such a one, and one that starts another
# copy of the game stays as it is, in the menu and in Steam.
#
# With --words it opens no box, and what it says is the text with its %s and behind it what belongs there: Setup says it in the player's language then
# (InWords in port/setup/desktop_unix.c). So a text that changes here has to change in port/words/setup-*.txt as well.
here="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
data="${XDG_DATA_HOME:-$HOME/.local/share}"
program="$here/Holmcross"
[ -f "$program" ] || program="$here/wildarms"              # in the package for tests
entry="$data/applications/holmcross.desktop"
old="$data/applications/wildarms.desktop"
[ -f "$old" ] && entry="$old"

how="$1"

# TEXT [WHAT...]: %s in the text is one of them, in their order
say() {
    if [ "$how" = --words ]; then
        printf '%s' "$1"; shift
        for what; do printf '\037%s' "$what"; done
        return
    fi
    text="$1"; shift
    text="$(printf "$text" "$@")"
    echo "$text"
    if [ -n "$DISPLAY$WAYLAND_DISPLAY" ] && command -v kdialog > /dev/null; then kdialog --title "Holmcross" --msgbox "$text"; fi
}

chmod +x "$program"
wrong="$("$program" --check 2>&1 > /dev/null)"
case $? in
    0) ;;
    126|127) say "Holmcross cannot start here: the system has no 32-bit C library (glibc), or this folder may hold no programs.
%s" "$wrong"
        exit 1 ;;
    *)  say "%s" "$(echo "$wrong" | sed -n '/STOP /,/^    /{s/.*STOP //;/^    /d;p}')"
        exit 1 ;;
esac

# the desktop entry's own rules for special characters in a path
path="$(printf '%s' "$here" | sed 's/\\/\\\\/g')"
command="$(printf '%s' "$program" | sed 's/\\/\\\\\\\\/g; s/["`$]/\\\\&/g; s/%/%%/g')"

# another copy of the game that is still there has the entry
if [ -f "$entry" ] && ! grep -qxF "Exec=\"$command\"" "$entry"; then
    other="$(sed -n 's/^Path=//p' "$entry" | sed 's/\\\\/\\/g')"
    if [ "$other" != "$here" ] && { [ -f "$other/wildarms" ] || [ -f "$other/Holmcross" ]; }; then
        say "The application menu has an entry for the game already, which starts the copy in
%s
It stays as it is. To have this copy instead, delete that entry and run this again:
%s" "$other" "$entry"
        exit 0
    fi
fi
mkdir -p "$(dirname "$entry")"
cat > "$entry" <<END
[Desktop Entry]
Type=Application
Name=Holmcross
Comment=Wild Arms, a native port
Comment[fr]=Wild Arms, un portage natif
Comment[de]=Wild Arms, ein nativer Port
Comment[it]=Wild Arms, un port nativo
Comment[es]=Wild Arms, un port nativo
Exec="$command"
Path=$path
Categories=Game;
Terminal=false
Icon=$path/Holmcross.png
END
chmod +x "$entry"

# Steam's own list of programs that are not from Steam: names and paths lie in it as they are
inSteam() { for list in "$data"/Steam/userdata/*/config/shortcuts.vdf "$HOME"/.steam/steam/userdata/*/config/shortcuts.vdf; do [ -f "$list" ] && grep -qaF "$1" "$list" && return 0; done; return 1; }
if inSteam "$program"; then
    say "Steam has this game in its library already: look under Non-Steam."
elif inSteam "Wild Arms" || inSteam "Holmcross"; then
    say "Steam has an entry for the game already, which starts another copy; it stays as it is. To start this one with it: its Properties in Steam, Target:
\"%s\"" "$program"
elif command -v steamos-add-to-steam > /dev/null && steamos-add-to-steam "$entry" > /dev/null 2>&1; then
    say "Holmcross has been passed on to Steam: look in the library under Non-Steam."
else
    say "Holmcross is in the application menu. In Steam: Games, Add a Non-Steam Game, tick Holmcross."
fi
