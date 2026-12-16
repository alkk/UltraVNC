---
worth: yes
added: 2026-12-16
---
# Normalize line endings

Most sources inherited from UltraVNC are committed with CRLF, newer files with LF, and at least one file is mixed. There is no `.gitattributes`. Tools that rewrite a file in text mode silently convert it to LF and produce a whole-file diff, and `git diff --check` flags every added line of a CRLF file. Convert the tree to LF in one commit, add a `.gitattributes` (`* text=auto eol=lf`, with explicit `-text` for binaries and any file that must stay CRLF, such as `.rc` if windres needs it), and list that commit in `.git-blame-ignore-revs`. `git ls-files --eol` shows the current state.
