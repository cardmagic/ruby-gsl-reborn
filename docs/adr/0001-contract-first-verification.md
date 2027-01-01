# ADR 0001: Contract-first verification

## Status

Accepted

## Context

The C extension in `ext/gsl_native` is legacy C and carries memory-safety
risk. Changes to this code are increasingly written by automated coding
agents, so review focuses on contracts and on the checks that enforce
them, rather than on line-by-line code review.

[docs/CONTRACTS.md](../CONTRACTS.md) holds the invariants every
`ext/gsl_native` entry point must keep.

## Decision

Contracts and the checks that enforce them are the oracle for a change.
Those checks are the test suite, fuzz harnesses and their seed corpora,
sanitizer jobs, and the invariants in `docs/CONTRACTS.md`.

A change must keep those checks green. A change must not weaken them.

This rule will be enforced by a required `oracle-guard` CI status check.
That check is decided and is being added; it is not running yet.

The only exception is a change the maintainer explicitly approves in
advance for that specific change. There is no label override. Code-owner
review stays advisory.

## What counts as weakening a contract

Weakening includes:

- deleting or loosening tests or assertions
- adding skips or omits
- removing or narrowing fuzz harnesses or seed corpora
- removing sanitizer flags or adding sanitizer suppressions
- loosening the invariants in `docs/CONTRACTS.md`

A change that does any of these without prior maintainer approval for
that specific change weakens the contract, even when the remaining
checks stay green.

## Consequences

Authors, including automated coding agents, treat the oracle as the
source of truth. A failing check is a defect in the change until the
maintainer approves a specific exception.

Keeping the remaining checks green is required. A change that weakens
the oracle can still pass those remaining jobs, so the forthcoming
required `oracle-guard` check will block such weakenings.

Review spends its time on whether the contracts still hold and whether
the enforcing checks stayed intact. Code-owner review remains advisory.
