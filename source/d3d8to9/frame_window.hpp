#pragma once

#include <algorithm>
#include <cstddef>
#include <iterator>

// One sample per successful Present interval, including pacing and stalls.
// Bound the buffer even with uncapped frame rates.
struct FrameWindow
{
	static constexpr size_t capacity = 2048;
	static constexpr double windowMs = 3000;	// a window spans at least this much wall time

	double intervals[capacity]{};
	size_t count = 0;
	double elapsed = 0;

	bool Add(double ms)
	{
		if (ms <= 0)
			return false;
		if (count >= std::size(intervals))
			return true;	// window already full; the caller resets it, never write past the end
		intervals[count++] = ms;
		elapsed += ms;
		if (elapsed < windowMs && count < std::size(intervals))
			return false;
		std::sort(intervals, intervals + count);
		return true;
	}

	double Percentile(size_t percent) const
	{
		if (!count)
			return 0;
		return intervals[(count * percent + 99) / 100 - 1];
	}

	void Reset()
	{
		count = 0;
		elapsed = 0;
	}
};
