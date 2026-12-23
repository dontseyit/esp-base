# Security

## Reporting

Report a vulnerability privately through GitHub: **Security** tab, **Report a vulnerability**. Please do not open a public issue for it. You should hear back within a week.

## Scope

esp-base serves HTTP without TLS and is meant for a trusted LAN. [docs/explanation/security.md](docs/explanation/security.md) lists the protections it provides and what remains the project's job: passwords before shipping, flash encryption, Secure Boot.

Reports about those documented limits are out of scope. Reports about a protection not working as documented are in scope.

Only the latest release receives fixes.
