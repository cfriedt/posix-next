<p align="center">
  <img src="doc/_static/posix-next-logo.png" alt="posix-next" width="256">
</p>

<h1 align="center">posix-next</h1>

<p align="center">
  <em>The next-generation of Zephyr's POSIX reference design.</em>
</p>

<p align="center">
  <a href="https://github.com/cfriedt/posix-next/actions/workflows/twister.yml">
    <img src="https://github.com/cfriedt/posix-next/actions/workflows/twister.yml/badge.svg" alt="Twister">
  </a>
  <a href="https://github.com/cfriedt/posix-next/actions/workflows/coverage.yml">
    <img src="https://github.com/cfriedt/posix-next/actions/workflows/coverage.yml/badge.svg" alt="Coverage">
  </a>
  <a href="https://app.codecov.io/gh/cfriedt/posix-next">
    <img src="https://codecov.io/gh/cfriedt/posix-next/branch/main/graph/badge.svg" alt="Codecov.io">
  </a>
  <a href="https://github.com/cfriedt/posix-next/actions/workflows/asan.yml">
    <img src="https://github.com/cfriedt/posix-next/actions/workflows/asan.yml/badge.svg" alt="ASAN">
  </a>
  <a href="https://github.com/cfriedt/posix-next/actions/workflows/codeql.yml">
    <img src="https://github.com/cfriedt/posix-next/actions/workflows/codeql.yml/badge.svg" alt="CodeQL">
  </a>
</p>

<p align="center">
  <a href="https://github.com/cfriedt/posix-next/actions/workflows/ubsan.yml">
    <img src="https://github.com/cfriedt/posix-next/actions/workflows/ubsan.yml/badge.svg" alt="UBSAN">
  </a>
  <a href="https://github.com/cfriedt/posix-next/actions/workflows/scan-build.yml">
    <img src="https://github.com/cfriedt/posix-next/actions/workflows/scan-build.yml/badge.svg" alt="Scan-Build">
  </a>
  <a href="https://github.com/cfriedt/posix-next/actions/workflows/docs.yml">
    <img src="https://github.com/cfriedt/posix-next/actions/workflows/docs.yml/badge.svg" alt="Documentation">
  </a>
  <a href="https://github.com/cfriedt/posix-next/actions/workflows/cpp.yml">
    <img src="https://github.com/cfriedt/posix-next/actions/workflows/cpp.yml/badge.svg" alt="C++">
  </a>
  <a href="https://github.com/cfriedt/posix-next/actions/workflows/llvm.yml">
    <img src="https://github.com/cfriedt/posix-next/actions/workflows/llvm.yml/badge.svg" alt="LLVM">
  </a>
  <a href="https://github.com/cfriedt/posix-next/actions/workflows/bisect.yml">
    <img src="https://github.com/cfriedt/posix-next/actions/workflows/bisect.yml/badge.svg" alt="Bisect">
  </a>
  <a href="https://github.com/cfriedt/posix-next/blob/main/LICENSE">
    <img src="https://img.shields.io/badge/license-Apache--2.0-blue.svg" alt="License">
  </a>
</p>

---

## What is posix-next?

**posix-next** is an out-of-tree [Zephyr RTOS](https://zephyrproject.org/)
module that serves as a staging tree for upstream POSIX API features. It tracks ahead of what is upstream and aims to improve the cadence of feature development and testing. In terms of conformance, **posix-next** targets the [POSIX.1-2018](https://pubs.opengroup.org/onlinepubs/9699919799/) release (Issue 7), although there is some support for [POSIX.1-2024](https://pubs.opengroup.org/onlinepubs/9799919799/) (Issue 8).

Key goals:

- **Portability** — run POSIX applications on Zephyr with minimal changes.
- **Conformance** — track the full POSIX option groups and work toward the PSE51/52/53/54 profiles.
- **Linux parity** — validate behavior against Linux using `native_sim` and real hardware.

## Documentation

| Resource | Link |
|----------|------|
| Guides & overview | [cfriedt.github.io/posix-next](https://cfriedt.github.io/posix-next/) |
| Getting started | [Getting Started](https://cfriedt.github.io/posix-next/getting_started/index.html) |
| API reference (Doxygen) | [Doxygen HTML](https://cfriedt.github.io/posix-next/doxygen/html/index.html) |
| POSIX symbol search | [Symbol search](https://cfriedt.github.io/posix-next/posix/symbols.html) |
| Option groups | [Option groups](https://cfriedt.github.io/posix-next/posix/option_groups/index.html) |
| Conformance status | [Conformance](https://cfriedt.github.io/posix-next/posix/conformance/index.html) |

## Quick start

See the full
[Getting Started](https://cfriedt.github.io/posix-next/getting_started/index.html)
guide for workspace setup, SDK installation, and sample applications.

## Contributing

Contributions are welcome! Please open an issue or pull request on
[GitHub](https://github.com/cfriedt/posix-next).

Changes to the Zephyr tree are carried as patches under `zephyr/patches/` and submitted
upstream with `west patch submit` (see `doc/upstreaming.rst`).

## License

This project is licensed under the [Apache License 2.0](LICENSE).
