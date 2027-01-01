#!/bin/sh
# Rebuild spec.html and spec.md from src/*.md. Needs pandoc.
set -e
cd "$(dirname "$0")/src"
parts=
for f in intro goals rationale rationale-syntax rationale-linear-types \
    rationale-error-handling rationale-capabilities syntax modules types \
    type-classes declarations statements expressions linearity builtins \
    austral-memory austral-pervasive ffi c-ffi style-guide history appendix-a
do parts="$parts $f.md"; done
pandoc --standalone --toc --toc-depth=2 --mathjax --template=template.html \
    --lua-filter=../links.lua $parts -o ../spec.html
# so that the page opens from disk
sed -i -e 's|/assets/spec\.css|spec.css|g' -e 's|/assets/spec/||g' ../spec.html
# spec.md is for reading on GitHub, which shows HTML files as source
pandoc --standalone --toc --toc-depth=2 --to=gfm --wrap=preserve \
    --lua-filter=../links.lua --template=../md.template --metadata title="The austral-c Language Specification" \
    $parts -o ../spec.md
sed -i -e 's|/assets/spec/||g' ../spec.md
