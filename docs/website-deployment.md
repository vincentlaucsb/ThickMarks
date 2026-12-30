# Deploy ThickMarks with Docker

`vincela-web` forwards only `/thickmarks/` to `thickmarks-web:80` over the
existing `proxy-net`. ThickMarks has its own Compose project, Nginx image and
[Website workflow](../.github/workflows/website.yml). Updating it leaves
the main container running. No new published port, server checkout, registry,
rsync directory or host Nginx configuration is needed.

## One-time setup

1. **Route the prefix.** Deploy the companion change to `nginx.conf` in
   `vincentlaucsb/vinceladotcom` through its usual master workflow. The route
   resolves the container name at request time. Until the first deployment,
   the prefix can return 502 while the rest of the site continues working.

2. **Connect the ThickMarks workflow.** In ThickMarks, create the GitHub
   environment `thickmarks-production` restricted to master. Use the existing
   Linux x86-64 Docker host and a non-root SSH account already authorized for
   Docker and Compose v2 without sudo. Check with `docker compose version`
   and `docker network inspect proxy-net` on that host. Standard
   [Docker group access](https://docs.docker.com/engine/install/linux-postinstall/)
   carries root-level privileges. Protect this environment accordingly.

   | Environment setting | Value |
   | --- | --- |
   | Variable `DEPLOY_HOST` | SSH hostname or IP, same destination as `DROPLET_HOST` |
   | Variable `DEPLOY_USER` | Docker-capable SSH user, e.g. the existing `DROPLET_USER` |
   | Variable `DEPLOY_PORT` | Only needed for a port other than 22 |
   | Secret `DEPLOY_SSH_KEY` | Private key authorized for that account |
   | Secret `DEPLOY_KNOWN_HOSTS` | Independently verified SSH host key line |

   GitHub repository secrets are scoped to their repository. Supply the key
   from your trusted key store. If using the new `thickmarks-deploy` key, add
   its **public** half to the Docker account's `~/.ssh/authorized_keys` first.

   To get the host key line without ssh-keyscan, run this in the provider's
   trusted console. Enter the exact DEPLOY_HOST, or `[hostname]:port` for a
   nonstandard port. Copy the resulting single line to DEPLOY_KNOWN_HOSTS.

   ```sh
   read -r -p 'SSH host field: ' host
   awk -v host="$host" '$1 == "ssh-ed25519" {print host, $1, $2}' /etc/ssh/ssh_host_ed25519_key.pub
   ```

3. **Launch.** Merge the ThickMarks changes and review the Website run while
   deployment is disabled. From the ThickMarks checkout with GitHub CLI:

   ```sh
   gh variable set THICKMARKS_DEPLOY_ENABLED --body true
   gh workflow run website.yml --ref master
   gh run list --workflow website.yml --limit 3
   ```

   Follow the new run in Actions. Subsequent master pushes deploy automatically.
   The runner sends the tested image over SSH with `docker load`, then supplies
   Compose over stdin. It checks the live prefix, nested routes, module MIME,
   project bytes and 404s. A single-container replacement can briefly return 502.

## Disable and recover

Run `gh variable delete THICKMARKS_DEPLOY_ENABLED` and let active jobs finish.
Failed transfers leave the running container alone. A failed startup or smoke
check attempts to restore the previous image, or removes the failed first
deployment. Check the job log for the outcome. To retry, launch a fresh run.

For manual rollback, take the numeric tag from the log's **Previous image**
line. In a trusted SSH session on the host, use the Compose file from the
downloaded website artifact and substitute the actual tag for `42-1`:

```sh
THICKMARKS_TAG=42-1 docker compose -p thickmarks -f docker-compose.yml up -d --no-build --pull never --wait
```

Run `bash deploy/smoke.sh` from the matching extracted artifact to verify the
live site. Tagged images stay on the host for rollback. Monitor disk usage.

## Local preview and checks

Follow [build.md](build.md) for CMake, Ninja, the compiler and VCPKG_ROOT.
Use Node 24.24.0 and Docker with Linux containers. From a clean checkout on
Ubuntu with Bash, unzip, curl and actionlint:

```sh
export ASTRO_TELEMETRY_DISABLED=1
cmake --preset core
cmake --build --preset core -j 3 --target thickmarks_tests thickmarks_authoring
ctest --preset core --no-tests=error
npm ci --prefix authoring
npm test --prefix authoring
npm ci --prefix website
(cd website && npx playwright install --with-deps chromium --only-shell)
npm run build --prefix website
npm test --prefix website
actionlint .github/workflows/website.yml
docker compose -f website/docker-compose.yml build
docker run --rm -p 127.0.0.1:8080:80 thickmarks-site:local
```

Open <http://127.0.0.1:8080/thickmarks/>. Stop with Ctrl+C. The preview
needs no proxy network. For the desktop checks with Qt, also run
`cmake --preset release`, `cmake --build --preset release` and
`ctest --preset release`. Ordinary native builds do not need Node or Docker.

PRs and master builds validate the [offline kit](../authoring/README.md),
browser downloads and native recalculation. The workflow's packaging step
runs the real Nginx image on loopback and simulates transfer, stale build and
rollback scenarios without credentials. The 14-day review artifacts contain
the tested image, static files, deployment scripts and separate previews.
Only the contents of `website/dist/` are served. Source links point to the
checkout revision. When public release assets cannot be verified, the site
links to release history.
