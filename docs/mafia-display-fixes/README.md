# Mafia FusionFix — pull-request review bundle

Start with `PR_BODY.md` (paste into a draft GitHub PR) and `INVESTIGATION.md` (human-readable root causes, tracing, exact native patch sites and current upstream integration guidance). `REGRESSION.md` separates confirmed runtime behavior from unit/static verification and outstanding tests.

`reference/` contains the source from the validated standalone four-mode companion package, with the original build instructions and test results, plus the new flag-only LAA check. It intentionally excludes compiled executables, ASIs, original game files and generated installer payloads. The source patch generator operates on a user's matching local Setup.exe. The legacy package generator's previous test-archive input is not included; it is unnecessary for reviewing the fixes or reproducing Setup and ASI builds.

This bundle prepares a maintainer review; it is not an already merged or compile-tested diff against current upstream master. The recommended final integration is into Mafia.FusionFix.asi and a local Setup patch mechanism, not installing the legacy companion next to the current upstream window controller. No GitHub branch or PR has been published by this preparation.
