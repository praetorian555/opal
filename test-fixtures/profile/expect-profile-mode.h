#pragma once

#ifndef OPAL_TEST_EXPECT_TRACY
#error The fixture must specify the expected profiling mode.
#endif

#if OPAL_TEST_EXPECT_TRACY
#if !defined(OPAL_PROFILING) || !defined(OPAL_PROFILER_TRACY)
#error Opal must propagate both profiling defines to a Tracy consumer.
#endif
#if !defined(TRACY_ENABLE) || !defined(TRACY_ON_DEMAND)
#error Opal must propagate the on-demand Tracy client defines to a Tracy consumer.
#endif
#else
#if defined(OPAL_PROFILING) || defined(OPAL_PROFILER_TRACY)
#error Unprofiled consumers must not get either Opal profiling define.
#endif
#if defined(OPAL_TEST_FOREIGN_TRACY) != defined(TRACY_ENABLE) || defined(TRACY_ON_DEMAND)
#error Unprofiled Opal must be independent of Tracy, even when another target defines TRACY_ENABLE.
#endif
#endif
