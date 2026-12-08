#!/usr/bin/env bash
set -euo pipefail

test "$GITHUB_EVENT_NAME" = push
test "$GITHUB_REF" = refs/heads/develop
test "$(git rev-parse HEAD)" = "$GITHUB_SHA"

asset=dist/release/l4d2-hibernation-manager-linux.zip
tag=channel/develop
tag_ref=refs/tags/$tag
test -s "$asset"
unzip -tq "$asset"

remote_head="$(git ls-remote --exit-code origin "$GITHUB_REF" | cut -f1)"
if [[ "$remote_head" != "$GITHUB_SHA" ]]; then
    printf 'El commit %s ya no es la punta de develop; se omite la publicación.\n' "$GITHUB_SHA"
    exit 0
fi

remote_tag="$(git ls-remote --refs origin "$tag_ref" | cut -f1)"
git push "--force-with-lease=$tag_ref:$remote_tag" origin "$GITHUB_SHA:$tag_ref"

notes="$(mktemp)"
trap 'rm -f -- "$notes"' EXIT
{
    printf 'Paquete Develop para servidores L4D2 Linux x86.\n\n'
    printf -- '- Commit: [%s](%s/%s/commit/%s)\n' "$GITHUB_SHA" "$GITHUB_SERVER_URL" "$GITHUB_REPOSITORY" "$GITHUB_SHA"
    printf -- '- CI: [#%s](%s/%s/actions/runs/%s)\n' "$GITHUB_RUN_ID" "$GITHUB_SERVER_URL" "$GITHUB_REPOSITORY" "$GITHUB_RUN_ID"
} > "$notes"

if gh release view "$tag" >/dev/null 2>&1; then
    gh release upload "$tag" "$asset" --clobber
else
    gh release create "$tag" "$asset" --draft --verify-tag --title Develop --notes-file "$notes"
fi
gh release edit "$tag" --draft=false --prerelease --latest=false --notes-file "$notes"
