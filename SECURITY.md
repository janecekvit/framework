# Security policy

## Reporting a vulnerability

**Do not open a public issue for a vulnerability.** Report it privately through GitHub: on [the repository's Security tab](https://github.com/janecekvit/framework/security), choose **Report a vulnerability**. Only the maintainer sees the report.

Include what you can of:

- the version of the library, the compiler and the language standard;
- the shortest program that shows the problem, and what a sanitizer reports for it;
- how input from outside the program can reach it.

A confirmed vulnerability is fixed in a new version, and the release notes name the fix.

## Scope

The headers under `include/` and the CMake files a consumer uses. The tests and the examples are not installed.

## Supported versions

Only the [latest release](https://github.com/janecekvit/framework/releases/latest) gets fixes.
