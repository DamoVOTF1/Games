#!/bin/bash
# Publishes a version of The Collapse: .claude/release.sh "v0.018: what changed"
# Set the version in DefaultGame.ini and write the changelog first. This commits everything, points the download link in
# README.md at the new version, merges the-collapse into main, and puts the zip on the downloads branch. That branch only
# ever has one commit with the latest zip in it, so it does not grow. No version gets a branch of its own.
set -e
cd "$(dirname "$0")/.."
VERSION=$(sed -n 's/^ProjectVersion=//p' TheCollapse/Config/DefaultGame.ini | tr -d '\r')
NAME="TheCollapse-v$VERSION"
grep -q "^## v$VERSION " TheCollapse/CHANGELOG.md || { echo "CHANGELOG.md says nothing about v$VERSION"; exit 1; }
# Names that clash with inherited ones do not build with Microsoft's compiler. Needs the stand-in headers in /tmp/uht.
if [ -f /tmp/uht/ship.rsp ]; then
  CLASH=$(cd TheCollapse/Source/TheCollapse && python3 ../../../.claude/hides.py ship $(find . -name '*.cpp' | sed 's|^\./||') | grep -v "looked at" || true)
  [ -z "$CLASH" ] || { echo "Not released. $CLASH"; exit 1; }
fi
# What the release on GitHub says, once the game has been built: what is new, and how to play it.
# The last ten versions are in there, because nobody builds every one.
{ echo "## How to play"; sed -n '/^To play:/,$p' TheCollapse/Tools/ForFriends.txt | tail -n +2 | tr -d '\r'
  echo; echo "# What is new"; echo
  awk '/^## v/ { ++n } n > 10 { exit } n' TheCollapse/CHANGELOG.md; } > TheCollapse/Tools/ReleaseNotes.md
sed -i -E "s/(TheCollapse-|The Collapse )v[0-9]+\.[0-9]+/\1v$VERSION/g" README.md
grep -q "raw/downloads/$NAME.zip" README.md || { echo "The download link in README.md is missing"; exit 1; }
git add -A . && git commit -qm "$1" && git push -q origin the-collapse
git fetch -q origin main && git checkout -q main && git merge -q --ff-only FETCH_HEAD
git merge -q --no-ff the-collapse -m "Merge The Collapse v$VERSION"

# The zip goes up before the link to it does.
WORK=$(mktemp -d)
git archive --format=zip --add-virtual-file="$NAME/Tools/Commit.txt:$(git rev-parse main)"$'\r\n' --prefix="$NAME/" -o "$WORK/$NAME.zip" main:TheCollapse
BLOB=$(git hash-object -w "$WORK/$NAME.zip")
TREE=$(printf '100644 blob %s\t%s\n' "$BLOB" "$NAME.zip" | git mktree)
COMMIT=$(git commit-tree "$TREE" -m "The Collapse v$VERSION")
git push -q --force origin "$COMMIT:refs/heads/downloads"
git push -q origin main
git checkout -q the-collapse

LINK=$(grep -o "https://[^)]*$NAME.zip" README.md | head -1)
curl -sSL --fail -o "$WORK/got.zip" "$LINK" && cmp "$WORK/got.zip" "$WORK/$NAME.zip" && echo "The link in README.md works: $LINK"
rm -rf "$WORK"
git ls-remote --heads origin
