<!--
   ****************************************************************************
    MobilityDB / MEOS Specification — Interpolation of a Combined Value
    Copyright(c) MobilityDB Contributors

    This documentation is licensed under a Creative Commons Attribution-Share
    Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
   ****************************************************************************
-->

# Interpolation of a Combined Value — Behaviour Specification

| | |
|---|---|
| Version | v1.0.0 |
| Scope | The interpolation of a temporal pose and of a temporal circular buffer built from a temporal point and a temporal float |
| Reference | `meos/src/pose/tpose.c` (`tpose_make`), `meos/src/cbuffer/tcbuffer.c` (`tcbuffer_make`) |

## 1. Scope and intent

A temporal value has one interpolation for the whole of it, while the
temporal point and the temporal float a pose or a circular buffer is built
from each have their own. The direction and the speed of a trip, which
`azimuth` and `speed` answer, are step values, since they hold along each
segment, and the trip they come from is linear. This document states what
the combination of the two answers between the instants. It is prescriptive.

## 2. Notation

*Point* and *float* are the operands: the float is the rotation of a
temporal pose or the radius of a temporal circular buffer. *Linear* and
*step* are the interpolations of an operand between two instants.

## 3. The rule

| point | float | result |
|---|---|---|
| linear | linear | linear |
| linear | step | linear, a new sequence starting where the float changes |
| step | step | step |
| step | linear | step: the float is read at the instants of either operand |

In the second row the float holds its value while the point moves. The
result is a sequence set: each sequence has the constant value of the float
and excludes its upper bound where the float changes, the next sequence
starting there with the new value. A float that repeats its value starts
no sequence, and a change at the last instant makes a sequence of one instant.
At every timestamp the point and the float of this result are those of the
operands. A discrete operand gives a discrete result, at the instants the
other operand is defined on.

The float is split by the function that converts a step value to linear
interpolation (`temporal_set_interp`, SQL `setInterp`), so for a point with
linear interpolation `tpose(point, float)` and
`tpose(point, setInterp(float, 'linear'))` are the same value. The function
`synchronize_tpoint_tfloat` holds the rule for every constructor that
combines a point and a float.

## 4. Rejected alternatives

- **A linear float between the instants.** A vehicle on a straight segment
  then turns along it towards the direction of the next one, and its radius
  grows ahead of its speed: the result states values that no operand has.
- **A step result.** The point then jumps from instant to instant, which
  loses the movement the point states.
- **An error for two different interpolations.** The caller has a remedy,
  `setInterp`, which is the same one for every call, so the function applies
  it.

## 5. Versioning and stability

The minor version rises with each function that follows the rule of section
3; the major version rises when a row of its table changes.

## 6. Out of scope

The lifted functions of two temporal values, whose result has the
interpolation stated with each function, and the interpolation of a rotation
itself, stated in the
[design notes of temporal poses](../contributing/tpose_design_notes.md).

## 7. References

- [meos-naming](meos-naming.md)
- [Design notes of temporal poses](../contributing/tpose_design_notes.md)
