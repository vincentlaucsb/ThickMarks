#!/usr/bin/env bash
# Only use loopback for the container test. No SSH credentials or live requests.
set -euo pipefail
cd build/website
container=$(docker run -d -p 127.0.0.1::80 "thickmarks-site:$THICKMARKS_TAG")
trap 'docker rm -f "$container" >/dev/null' EXIT
url="http://$(docker port "$container" 80/tcp)"
bash deploy/smoke.sh "$url/thickmarks"
[[ $(curl -sS -o /dev/null -w '%{http_code}' "$url/") == 404 ]]
[[ $(curl -sS -o /dev/null -w '%{http_code}' "$url/thickmarks") == 308 ]]

# Run the production control flow with local substitutes for both transports.
export DEPLOY_USER=fixture DEPLOY_HOST=example.invalid DEPLOY_SSH_KEY=dummy DEPLOY_KNOWN_HOSTS=dummy
export GITHUB_REPOSITORY=fixture/repo GITHUB_REF_NAME=master GITHUB_SHA=latest GITHUB_RUN_ATTEMPT=1
gh() { echo "${HEAD_SHA:-latest}"; }
ssh() {
    [[ "$*" == *"StrictHostKeyChecking=yes"* ]] || return 1
    case "$*" in
        *"docker network inspect proxy-net") ;;
        *"docker ps "*) cat current ;;
        *"docker load") [[ ${FAIL:-} != transfer ]] ;;
        *"docker compose -p thickmarks -f - up "*)
            [[ $* =~ THICKMARKS_TAG=([0-9]+-[0-9]+) ]] || return 1
            echo "thickmarks-site:${BASH_REMATCH[1]}" > current
            cat >/dev/null ;;
        *) return 1 ;;
    esac
}
export -f gh ssh
run() { GITHUB_RUN_NUMBER=$1 bash deploy/deploy.sh; }
reject() { if run "$1"; then echo "Unexpected deployment $1" >&2; exit 1; fi; }
# Work on copies so the uploaded artifact retains the real smoke test.
fixture=$(mktemp -d)
trap 'docker rm -f "$container" >/dev/null; rm -rf -- "$fixture"' EXIT
cp -R deploy docker-compose.yml "$fixture/"
cd "$fixture"
touch image.tar.gz current
echo '[[ ${FAIL:-} != smoke ]]' > deploy/smoke.sh
run 1
FAIL=transfer reject 2
HEAD_SHA=newer reject 3
run 5
reject 4
FAIL=smoke reject 6
[[ $(cat current) == thickmarks-site:5-1 ]]
echo "Container and rollback checks passed"
