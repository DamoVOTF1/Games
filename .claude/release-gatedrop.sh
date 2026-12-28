#!/bin/bash
# Publishes a version of Gate Drop: .claude/release-gatedrop.sh "v0.002: what changed"
# Set the version in DefaultGame.ini and write the changelog first. It commits everything on gate-drop, merges that into main, and
# puts the zip on the downloads-gate-drop branch, which only ever has one commit with the latest zip in it.
# The Collapse has a script and a downloads branch of its own, and this touches neither.
set -e
cd "$(dirname "$0")/.."
[ "$(git branch --show-current)" = gate-drop ] || { echo "This is not the gate-drop branch"; exit 1; }
VERSION=$(sed -n 's/^ProjectVersion=//p' GateDrop/Config/DefaultGame.ini | tr -d '\r')
NAME="GateDrop-v$VERSION"
grep -q "^## v$VERSION " GateDrop/CHANGELOG.md || { echo "CHANGELOG.md says nothing about v$VERSION"; exit 1; }
{ echo "## How to play"; sed -n '/^To play:/,$p' GateDrop/Tools/ForFriends.txt | tail -n +2 | tr -d '\r'
  echo; echo "# What is new"; echo
  awk '/^## v/ { ++n } n > 10 { exit } n' GateDrop/CHANGELOG.md; } > GateDrop/Tools/ReleaseNotes.md
sed -i -E "s/(GateDrop-|Gate Drop )v[0-9]+\.[0-9]+/\1v$VERSION/g" README.md
grep -q "raw/downloads-gate-drop/$NAME.zip" README.md || { echo "The download link in README.md is missing"; exit 1; }
git add -A .
git diff --cached --quiet || git commit -qm "$1"
git push -q -u origin gate-drop
git fetch -q origin main && git checkout -q main && git merge -q --ff-only FETCH_HEAD
git merge -q --no-ff gate-drop -m "Merge Gate Drop v$VERSION"

# The zip goes up before the link to it does.
WORK=$(mktemp -d)
git archive --format=zip --add-virtual-file="$NAME/Tools/Commit.txt:$(git rev-parse main)"$'\r\n' --prefix="$NAME/" -o "$WORK/$NAME.zip" main:GateDrop
BLOB=$(git hash-object -w "$WORK/$NAME.zip")
TREE=$(printf '100644 blob %s\t%s\n' "$BLOB" "$NAME.zip" | git mktree)
COMMIT=$(git commit-tree "$TREE" -m "Gate Drop v$VERSION")
git push -q --force origin "$COMMIT:refs/heads/downloads-gate-drop"
git push -q origin main
git checkout -q gate-drop

LINK=$(grep -o "https://[^)]*$NAME.zip" README.md | head -1)
curl -sSL --fail -o "$WORK/got.zip" "$LINK" && cmp "$WORK/got.zip" "$WORK/$NAME.zip" && echo "The link in README.md works: $LINK"
rm -rf "$WORK"
git ls-remote --heads origin
