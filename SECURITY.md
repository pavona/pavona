# Security Policy

The Pavona Project takes security and security disclosures seriously, and fixes reported vulnerabilities swiftly.
It welcomes security research on its hardware and software, and commits to responding quickly, keeping reporters informed, and crediting them when the vulnerability is published.

## Scope

The policy covers the hardware, firmware, and software in the Pavona repository.
This includes collateral Pavona inherits from other projects, such as vendored third-party IP.
The [security documentation](./doc/security/README.md) describes what the design protects against.
Reports outside that scope are welcome as ordinary issues.

## How to report a vulnerability

Report a vulnerability by opening a draft advisory on the [Pavona security advisories page](https://github.com/pavona/pavona/security/advisories/new).
Reporters who prefer email can write to [security-disclosures@pavona.org](mailto:security-disclosures@pavona.org) instead.
Either way, a confirmed vulnerability is tracked in a GitHub security advisory.

A report should:

- identify the affected component, the release or commit, and the configuration needed to reproduce the issue;
- give reproduction steps, and a minimal proof of concept where one is possible;
- explain the security impact, and any mitigation the reporter is aware of;
- say whether and how the reporter wants credit in the advisory;
- optionally, propose a fix.

Reporters are expected to give the project a reasonable opportunity to investigate and fix the issue before disclosing it publicly, within the timeline described below.

## Security issue management

Reports are handled by the Pavona Security Response Team, a group of community members appointed by the Technical Steering Committee (TSC).
The team acknowledges and assesses a report within 1 week, deciding whether it is a vulnerability and which releases are affected.
The reporter is told the outcome, and kept informed of progress until publication.
A report that is not a vulnerability is closed with an explanation, and where appropriate the reporter is asked to open an ordinary public issue.

Until publication, the advisory is visible only to those who need it: the reporter, the Security Response Team, and the code owners for the affected component.

The advisory is published once the fix has landed in the main branch and all affected and supported release branches, and at most 90 days after the report is accepted.
The advisory lists the affected and fixed releases, and credits the reporter unless they asked not to be named.
Each accepted vulnerability is assigned a CVE.

Where a report concerns code derived from third-party collateral, the project fixes it on the same timeline, and forwards the report to the origin of the collateral where appropriate.
