#!/usr/bin/env bash
set -euo pipefail

note="The macOS files of this version follow in this release as soon as the Mac jobs are through."

if [ "${1:-}" = "--note" ]; then
    printf '\n%s\n' "$note"
    exit 0
fi

folder="${1:?give the folder with NyrexVJ-macos.zip and SHA256SUMS-macos.txt}"
archive="$folder/NyrexVJ-macos.zip"
sums="$folder/SHA256SUMS-macos.txt"
for file in "$archive" "$sums"; do
    if [ ! -s "$file" ]; then
        echo "$file is missing or empty"
        exit 1
    fi
done
if ! (cd "$folder" && sha256sum -c SHA256SUMS-macos.txt); then
    echo "The checksum of the macOS archive does not match"
    exit 1
fi

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

if [[ "$GITHUB_REF" == refs/tags/v* ]]; then
    tags=("$GITHUB_REF_NAME")
else
    version="$(sed -n 's/^project(NyrexVJ VERSION \([0-9][0-9.]*\).*/\1/p' CMakeLists.txt | head -n 1)"
    tags=(nightly)
    if [ -n "$version" ]; then
        tags+=("v$version")
    fi
fi

for tag in "${tags[@]}"; do
    if [[ "$GITHUB_REF" != refs/tags/v* ]]; then
        place="$(gh api "repos/$GITHUB_REPOSITORY/git/ref/tags/$tag" --jq .object.sha 2>/dev/null || true)"
        if [ "$place" != "$GITHUB_SHA" ]; then
            echo "The release $tag does not belong to this commit and stays as it is"
            continue
        fi
    fi
    if ! gh release view "$tag" > /dev/null 2>&1; then
        echo "There is no release $tag"
        continue
    fi
    here="$work/$tag"
    mkdir -p "$here"
    gh release download "$tag" --pattern SHA256SUMS.txt --dir "$here" --clobber
    { grep -v '[ *]NyrexVJ-macos\.zip' "$here/SHA256SUMS.txt" || true; cat "$sums"; } > "$here/joined"
    mv "$here/joined" "$here/SHA256SUMS.txt"
    gh release upload "$tag" "$here/SHA256SUMS.txt" --clobber
    gh release upload "$tag" "$archive" --clobber
    gh release view "$tag" --json body --jq .body > "$here/before.md"
    if grep -qF "$note" "$here/before.md"; then
        grep -vF "$note" "$here/before.md" > "$here/after.md" || true
        gh release edit "$tag" --notes-file "$here/after.md"
    fi
    echo "The macOS files were added to the release $tag"
done
