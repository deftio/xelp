# Release-test fixtures

These are real-shaped GitHub responses that the `gh` stub serves. The stub applies the script's own `--jq` expression to them with `jq`, so the tests exercise the exact query the release script sends.

* **check-runs-green.json** - `GET /repos/{owner}/{repo}/commits/{sha}/check-runs` with every CI job passing (sdk-examples skipped by its path filter), plus the neutral `CodeQL` run that code scanning posts.
* **pr-checks-green.json** - `gh pr checks --json name,bucket,state,workflow,link` for the same jobs.
* **default-setup-off.json** - `GET /repos/{owner}/{repo}/code-scanning/default-setup` with CodeQL default setup off.
* **required-status-checks.json** - `GET /repos/{owner}/{repo}/branches/master/protection/required_status_checks` requiring exactly the jobs in `tools/release-required-checks.txt`.
* **repo.json** - `GET /repos/{owner}/{repo}`, trimmed to the fields the scripts read.
* **release-runs.json** - `gh run list --workflow release.yml --event push --json databaseId,status,conclusion,headBranch,headSha`, captured from deftio/xelp: the failed v0.4.0 run, the successful v0.3.5 run and the failed v0.3.4 run.
* **release-run-jobs-failed.json** - `gh run view 46932713957 --json jobs` (the v0.4.0 run), trimmed to name, status and conclusion.

The tests derive the failing, running, skipped and missing variants from these with `jq`.
