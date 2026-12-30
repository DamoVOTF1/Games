#!/bin/bash
# Publishes a version of Fifth Point: .claude/release-fifthpoint.sh "v0.002: what changed"
# Set the version in DefaultGame.ini and write the changelog first. It commits everything on fifth-point, merges that into main, and
# puts the zip on the downloads-fifth-point branch, which only ever has one commit with the latest zip in it.
# The other games have scripts and downloads branches of their own, and this touches none of them.
set -e
cd "$(dirname "$0")/.."
[ "$(git branch --show-current)" = fifth-point ] || { echo "This is not the fifth-point branch"; exit 1; }
VERSION=$(sed -n 's/^ProjectVersion=//p' FifthPoint/Config/DefaultGame.ini | tr -d '\r')
NAME="FifthPoint-v$VERSION"
grep -q "^## v$VERSION " FifthPoint/CHANGELOG.md || { echo "CHANGELOG.md says nothing about v$VERSION"; exit 1; }
{ echo "## How to play"; sed -n '/^To play:/,$p' FifthPoint/Tools/ForFriends.txt | tail -n +2 | tr -d '\r'
  echo; echo "# What is new"; echo
  awk '/^## v/ { ++n } n > 10 { exit } n' FifthPoint/CHANGELOG.md; } > FifthPoint/Tools/ReleaseNotes.md
sed -i -E "s/(FifthPoint-|Fifth Point )v[0-9]+\.[0-9]+/\1v$VERSION/g" README.md
grep -q "raw/downloads-fifth-point/$NAME.zip" README.md || { echo "The download link in README.md is missing"; exit 1; }
git add -A .
git diff --cached --quiet || git commit -qm "$1"
git push -q -u origin fifth-point
git fetch -q origin main && git checkout -q main && git merge -q --ff-only FETCH_HEAD
git merge -q --no-ff fifth-point -m "Merge Fifth Point v$VERSION"

# The zip goes up before the link to it does.
WORK=$(mktemp -d)
git archive --format=zip --add-virtual-file="$NAME/Tools/Commit.txt:$(git rev-parse main)"$'\r\n' --prefix="$NAME/" -o "$WORK/$NAME.zip" main:FifthPoint
BLOB=$(git hash-object -w "$WORK/$NAME.zip")
TREE=$(printf '100644 blob %s\t%s\n' "$BLOB" "$NAME.zip" | git mktree)
COMMIT=$(git commit-tree "$TREE" -m "Fifth Point v$VERSION")
git push -q --force origin "$COMMIT:refs/heads/downloads-fifth-point"
git push -q origin main
git checkout -q fifth-point

LINK=$(grep -o "https://[^)]*$NAME.zip" README.md | head -1)
curl -sSL --fail -o "$WORK/got.zip" "$LINK" && cmp "$WORK/got.zip" "$WORK/$NAME.zip" && echo "The link in README.md works: $LINK"
rm -rf "$WORK"
git ls-remote --heads origin
