#pragma once

#include <algorithm>
#include <cstddef>
#include <iterator>

// One sample per successful Present interval, including pacing and stalls.
// Bound the buffer even with uncapped frame rates.
struct FrameWindow
{
	double intervals[2048]{};
	size_t count = 0;
	double elapsed = 0;

	bool Add(double ms)
	{
		if (ms <= 0)
			return false;
		intervals[count++] = ms;
		elapsed += ms;
		if (elapsed < 3000 && count < std::size(intervals))
			return false;
		std::sort(intervals, intervals + count);
		return true;
	}

	double Percentile(size_t percent) const
	{
		return intervals[(count * percent + 99) / 100 - 1];
	}

	void Reset()
	{
		count = 0;
		elapsed = 0;
	}
};
