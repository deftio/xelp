# Release-test fixtures

These are real-shaped GitHub responses that the `gh` stub serves. The stub applies the script's own `--jq` expression to them with `jq`, so the tests exercise the exact query the release script sends.

* **check-runs-green.json** - `GET /repos/{owner}/{repo}/commits/{sha}/check-runs` with every required job passing, plus the neutral `CodeQL` run that code scanning posts.
* **pr-checks-green.json** - `gh pr checks --json name,bucket,state,workflow,link` for the same jobs.
* **default-setup-off.json** - `GET /repos/{owner}/{repo}/code-scanning/default-setup` with CodeQL default setup off.
* **required-status-checks.json** - `GET /repos/{owner}/{repo}/branches/master/protection/required_status_checks` requiring exactly the jobs in `tools/release-required-checks.txt`.
* **repo.json** - `GET /repos/{owner}/{repo}`, trimmed to the fields the scripts read.

The tests derive the failing, running, skipped and missing variants from these with `jq`.
