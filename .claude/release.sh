#!/bin/bash
# Publishes a version of The Collapse: .claude/release.sh "v0.017: what changed"
# Set the version in DefaultGame.ini and write the changelog first. This commits everything, points the download link in
# README.md at the new version, merges the-collapse into main, and gives it a branch, so that the zip GitHub makes has its name
# and number.
set -e
cd "$(dirname "$0")/.."
VERSION=$(sed -n 's/^ProjectVersion=//p' TheCollapse/Config/DefaultGame.ini | tr -d '\r')
NAME="TheCollapse-v$VERSION"
if git ls-remote --exit-code --heads origin "$NAME" >/dev/null; then echo "$NAME is already out: raise the version first"; exit 1; fi
grep -q "^## v$VERSION " TheCollapse/CHANGELOG.md || { echo "CHANGELOG.md says nothing about v$VERSION"; exit 1; }
sed -i -E "s/(TheCollapse-|The Collapse )v[0-9]+\.[0-9]+/\1v$VERSION/g" README.md
git add -A . && git commit -qm "$1" && git push -q origin the-collapse
git fetch -q origin main && git checkout -q main && git merge -q --ff-only origin/main
git merge -q --no-ff the-collapse -m "Merge The Collapse v$VERSION"
git push -q origin main
git push -q origin "main:refs/heads/$NAME"
git checkout -q the-collapse
git ls-remote --heads origin main "$NAME"
