//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// The former per-point `element` / `resolve` machinery now lives inline in
// `utility/topology.hpp` : the bundle carries the per-field byte offsets and operator()
// launders `base + offset` directly. This translation unit is retained only so old include paths
// keep working; nothing here requires it. Remove once its includes are pruned.
//======================================================================================================================
#pragma once
