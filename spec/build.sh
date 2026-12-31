#!/bin/sh
# Rebuild spec.html from src/*.md. Needs pandoc.
set -e
cd "$(dirname "$0")/src"
parts=
for f in intro goals rationale rationale-syntax rationale-linear-types \
    rationale-error-handling rationale-capabilities syntax modules types \
    type-classes declarations statements expressions linearity builtins \
    austral-memory austral-pervasive ffi c-ffi style-guide history appendix-a
do parts="$parts $f.md"; done
pandoc --standalone --toc --toc-depth=2 --mathjax --template=template.html $parts -o ../spec.html
# so that the page opens from disk
sed -i -e 's|/assets/spec\.css|spec.css|g' -e 's|/assets/spec/||g' ../spec.html
