# Security Policy

## Supported versions

Security fixes are made for the latest 2.x minor release line, currently 2.4.x.

| Version | Supported |
| ------- | --------- |
| 2.4.x   | Yes       |
| < 2.4   | No        |

## Reporting a vulnerability

Please report suspected vulnerabilities privately through GitHub's private vulnerability reporting. On this repository, open the **Security** tab and choose **Report a vulnerability**. This opens a private GitHub Security Advisory that only the maintainers can see.

Please do not open a public issue for a suspected vulnerability.

We aim to respond to reports and will coordinate a fix and disclosure with you.

## GNU GSL

This gem links against the system GNU Scientific Library (GNU GSL), which is installed separately (for example via `libgsl-dev` or `brew install gsl`). Vulnerabilities in GNU GSL itself should be reported upstream to the [GNU GSL project](https://www.gnu.org/software/gsl/).
