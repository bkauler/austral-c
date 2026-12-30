# Austral syntax highlighting for Geany

Based on the Austral project's `editor/austral.vim` and the austral-c lexer.
Tested with Geany 2.0.

    mkdir -p ~/.config/geany/filedefs
    cp filetypes.Austral.conf ~/.config/geany/filedefs/

Then choose Tools > Configuration Files > filetype_extensions.conf, add this
line under `[Extensions]`, save, and restart Geany:

    Austral=*.aum;*.aui;

Limits: keywords and built-in types share one colour, matching ignores case,
and a single `"` inside a `"""` docstring upsets the highlighting after it.
