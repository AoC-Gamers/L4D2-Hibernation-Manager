#!/usr/bin/env bash
set -euo pipefail

test "$GITHUB_EVENT_NAME" = push
case "$GITHUB_REF" in
    refs/heads/main) title=Latest; prerelease=false; latest=true ;;
    refs/heads/develop) title=Develop; prerelease=true; latest=false ;;
    *) echo "Rama sin canal de publicación: $GITHUB_REF" >&2; exit 1 ;;
esac
test "$(git rev-parse HEAD)" = "$GITHUB_SHA"

asset=dist/release/l4d2-hibernation-manager-linux.zip
tag=channel/${title,,}
tag_ref=refs/tags/$tag
test -s "$asset"
unzip -tq "$asset"

remote_head="$(git ls-remote --exit-code origin "$GITHUB_REF" | cut -f1)"
if [[ "$remote_head" != "$GITHUB_SHA" ]]; then
    printf 'Se omite %s porque %s ya avanzó.\n' "$GITHUB_SHA" "$GITHUB_REF"
    exit 0
fi

# Docker consumes the original Develop filename. Latest uses the channel suffix.
if [[ "$latest" == true ]]; then
    latest_asset=dist/release/l4d2-hibernation-manager-latest-linux.zip
    mv -- "$asset" "$latest_asset"
    asset="$latest_asset"
fi

remote_tag="$(git ls-remote --refs origin "$tag_ref" | cut -f1)"
git push "--force-with-lease=$tag_ref:$remote_tag" origin "$GITHUB_SHA:$tag_ref"

notes="$(mktemp)"
trap 'rm -f -- "$notes"' EXIT
{
    printf 'Actualización del canal %s.\n\n' "$title"
    printf -- '- UTC: %s\n' "$(date -u +%FT%TZ)"
    printf -- '- Commit: [%s](%s/%s/commit/%s)\n' "$GITHUB_SHA" "$GITHUB_SERVER_URL" "$GITHUB_REPOSITORY" "$GITHUB_SHA"
    printf -- '- CI: [#%s, intento %s](%s/%s/actions/runs/%s/attempts/%s)\n' \
        "$GITHUB_RUN_ID" "$GITHUB_RUN_ATTEMPT" "$GITHUB_SERVER_URL" "$GITHUB_REPOSITORY" "$GITHUB_RUN_ID" "$GITHUB_RUN_ATTEMPT"
} > "$notes"

if gh release view "$tag" >/dev/null 2>&1; then
    gh release upload "$tag" "$asset" --clobber
else
    gh release create "$tag" "$asset" --draft --verify-tag --title "$title" --notes-file "$notes"
fi
gh release edit "$tag" --title "$title" --draft=false "--prerelease=$prerelease" "--latest=$latest" --notes-file "$notes"
