#pragma once

#include <juce_core/juce_core.h>

#include <array>

class SpectrumFifo
{
public:
    struct Frame { float left, right; };

    void push(const float* left, const float* right, int count) noexcept
    {
        const auto write = fifo.write(count);
        for (int i = 0; i < write.blockSize1; ++i)
            samples[static_cast<std::size_t>(write.startIndex1 + i)] = { left[i], right[i] };
        for (int i = 0; i < write.blockSize2; ++i)
            samples[static_cast<std::size_t>(write.startIndex2 + i)] = {
                left[write.blockSize1 + i], right[write.blockSize1 + i]
            };
    }

    int pop(Frame* destination, int count) noexcept
    {
        const auto read = fifo.read(count);
        for (int i = 0; i < read.blockSize1; ++i)
            destination[i] = samples[static_cast<std::size_t>(read.startIndex1 + i)];
        for (int i = 0; i < read.blockSize2; ++i)
            destination[read.blockSize1 + i] = samples[static_cast<std::size_t>(read.startIndex2 + i)];
        return read.blockSize1 + read.blockSize2;
    }

private:
    juce::AbstractFifo fifo { 8192 };
    std::array<Frame, 8192> samples {};
};
