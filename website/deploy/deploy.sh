#!/usr/bin/env bash
# Run from the unpacked, validated artifact. Only this step receives SSH settings.
set -euo pipefail
umask 077
port=${DEPLOY_PORT:-22}
release="$GITHUB_RUN_NUMBER-$GITHUB_RUN_ATTEMPT"
[[ $release =~ ^[1-9][0-9]*-[1-9][0-9]*$ ]]
[[ $DEPLOY_HOST =~ ^[A-Za-z0-9][A-Za-z0-9.-]*$ ]]
[[ $DEPLOY_USER =~ ^[a-z_][a-z0-9_-]*$ && $DEPLOY_USER != root ]]
[[ $port =~ ^[1-9][0-9]{0,4}$ ]] && (( port <= 65535 )) || exit 1
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
printf '%s\n' "$DEPLOY_SSH_KEY" > "$tmp/key"
printf '%s\n' "$DEPLOY_KNOWN_HOSTS" > "$tmp/hosts"
unset DEPLOY_SSH_KEY DEPLOY_KNOWN_HOSTS

remote="$DEPLOY_USER@$DEPLOY_HOST"
ssh_opts=(-F /dev/null -p "$port" -i "$tmp/key" -o IdentitiesOnly=yes -o BatchMode=yes
          -o StrictHostKeyChecking=yes -o "UserKnownHostsFile=$tmp/hosts" -o GlobalKnownHostsFile=/dev/null)
host() {
    ssh "${ssh_opts[@]}" "$remote" "$@"
}
start() {
    host "THICKMARKS_TAG=$1" docker compose -p thickmarks -f - up -d --no-build --pull never --wait --wait-timeout 60 < docker-compose.yml
}
check_branch() {
    local head
    head=$(gh api "repos/$GITHUB_REPOSITORY/commits/$GITHUB_REF_NAME" --jq .sha)
    [[ $head == "$GITHUB_SHA" ]] || { echo 'Branch advanced. Skipping stale build.' >&2; exit 1; }
}
check_branch
host docker network inspect proxy-net >/dev/null
old=$(host docker ps -a --filter label=com.docker.compose.project=thickmarks --filter label=com.docker.compose.service=thickmarks-web --format '{{.Image}}')
if [[ -n $old ]]; then
    [[ $old =~ ^thickmarks-site:([0-9]+)-([0-9]+)$ ]] || { echo "Unexpected current image: $old" >&2; exit 1; }
    run=${BASH_REMATCH[1]} attempt=${BASH_REMATCH[2]}
    (( GITHUB_RUN_NUMBER > run || (GITHUB_RUN_NUMBER == run && GITHUB_RUN_ATTEMPT > attempt) )) ||
        { echo 'Refusing stale release' >&2; exit 1; }
    echo "Previous image: $old"
fi
host docker load < image.tar.gz
check_branch
if ! start "$release" || ! bash deploy/smoke.sh; then
    echo "Deployment failed" >&2
    if [[ -n $old ]]; then
        echo "Restoring $old" >&2
        start "${old#*:}"
    else
        host docker compose -p thickmarks -f - down < docker-compose.yml
    fi
    exit 1
fi
