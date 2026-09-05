#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include <objbase.h>
#include <windows.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Media.Ocr.h>
#include <winrt/Windows.Security.Cryptography.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/base.h>

namespace
{
constexpr int kBytesPerPixel = 4;
constexpr int kEnhancedScale = 2;
constexpr size_t kLowPercentile = 5;
constexpr size_t kHighPercentile = 95;

struct BgraImage
{
    int width = 0;
    int height = 0;
    std::vector<uint8_t> pixels;
};

bool IsValidImageSize(int width, int height)
{
    if (width <= 0 || height <= 0)
    {
        return false;
    }

    constexpr size_t maximumSize = std::numeric_limits<size_t>::max();
    return static_cast<size_t>(width) <= maximumSize / kBytesPerPixel / static_cast<size_t>(height);
}

bool ReadBitmapPixels(HBITMAP bitmap, BgraImage& image)
{
    image = {};
    if (bitmap == nullptr)
    {
        return false;
    }

    BITMAP bitmapDetails{};
    if (GetObjectW(bitmap, sizeof(bitmapDetails), &bitmapDetails) != sizeof(bitmapDetails) ||
        !IsValidImageSize(bitmapDetails.bmWidth, bitmapDetails.bmHeight))
    {
        return false;
    }

    BITMAPINFO bitmapInfo{};
    bitmapInfo.bmiHeader.biSize = sizeof(bitmapInfo.bmiHeader);
    bitmapInfo.bmiHeader.biWidth = bitmapDetails.bmWidth;
    bitmapInfo.bmiHeader.biHeight = -bitmapDetails.bmHeight;
    bitmapInfo.bmiHeader.biPlanes = 1;
    bitmapInfo.bmiHeader.biBitCount = 32;
    bitmapInfo.bmiHeader.biCompression = BI_RGB;

    const size_t byteCount = static_cast<size_t>(bitmapDetails.bmWidth) * bitmapDetails.bmHeight * kBytesPerPixel;
    std::vector<uint8_t> pixels(byteCount);

    HDC screenDc = GetDC(nullptr);
    if (screenDc == nullptr)
    {
        return false;
    }

    const int copiedLines = GetDIBits(
        screenDc,
        bitmap,
        0,
        static_cast<UINT>(bitmapDetails.bmHeight),
        pixels.data(),
        &bitmapInfo,
        DIB_RGB_COLORS);
    ReleaseDC(nullptr, screenDc);

    if (copiedLines != bitmapDetails.bmHeight)
    {
        return false;
    }

    for (size_t offset = 3; offset < pixels.size(); offset += kBytesPerPixel)
    {
        pixels[offset] = 0xFF;
    }

    image.width = bitmapDetails.bmWidth;
    image.height = bitmapDetails.bmHeight;
    image.pixels = std::move(pixels);
    return true;
}

BgraImage ConvertToGrayscale(const BgraImage& source)
{
    BgraImage result{source.width, source.height, source.pixels};
    for (size_t offset = 0; offset < result.pixels.size(); offset += kBytesPerPixel)
    {
        const uint32_t blue = result.pixels[offset];
        const uint32_t green = result.pixels[offset + 1];
        const uint32_t red = result.pixels[offset + 2];
        const uint8_t gray = static_cast<uint8_t>((29 * blue + 150 * green + 77 * red) >> 8);

        result.pixels[offset] = gray;
        result.pixels[offset + 1] = gray;
        result.pixels[offset + 2] = gray;
        result.pixels[offset + 3] = 0xFF;
    }
    return result;
}

void NormalizeGrayscaleContrast(BgraImage& image)
{
    std::array<size_t, 256> histogram{};
    for (size_t offset = 0; offset < image.pixels.size(); offset += kBytesPerPixel)
    {
        ++histogram[image.pixels[offset]];
    }

    const size_t pixelCount = image.pixels.size() / kBytesPerPixel;
    const size_t lowTarget = pixelCount * kLowPercentile / 100;
    const size_t highTarget = pixelCount * kHighPercentile / 100;

    size_t accumulated = 0;
    uint32_t low = 0;
    for (; low < histogram.size(); ++low)
    {
        accumulated += histogram[low];
        if (accumulated > lowTarget)
        {
            break;
        }
    }

    accumulated = 0;
    uint32_t high = 0;
    for (; high < histogram.size(); ++high)
    {
        accumulated += histogram[high];
        if (accumulated > highTarget)
        {
            break;
        }
    }

    if (high <= low)
    {
        low = 0;
        while (low < histogram.size() && histogram[low] == 0)
        {
            ++low;
        }

        high = static_cast<uint32_t>(histogram.size() - 1);
        while (high > low && histogram[high] == 0)
        {
            --high;
        }

        if (high <= low)
        {
            return;
        }
    }

    for (size_t offset = 0; offset < image.pixels.size(); offset += kBytesPerPixel)
    {
        const uint32_t gray = image.pixels[offset];
        const uint8_t normalized = static_cast<uint8_t>(
            gray <= low ? 0 : gray >= high ? 255 : (gray - low) * 255 / (high - low));

        image.pixels[offset] = normalized;
        image.pixels[offset + 1] = normalized;
        image.pixels[offset + 2] = normalized;
    }
}

BgraImage ScaleGrayscale2x(const BgraImage& source)
{
    const int targetWidth = source.width * kEnhancedScale;
    const int targetHeight = source.height * kEnhancedScale;
    BgraImage result{targetWidth, targetHeight};
    result.pixels.resize(static_cast<size_t>(targetWidth) * targetHeight * kBytesPerPixel);

    for (int targetY = 0; targetY < targetHeight; ++targetY)
    {
        const int sourceY = targetY / kEnhancedScale;
        const int nextY = std::min(sourceY + 1, source.height - 1);
        const bool blendY = (targetY & 1) != 0;

        for (int targetX = 0; targetX < targetWidth; ++targetX)
        {
            const int sourceX = targetX / kEnhancedScale;
            const int nextX = std::min(sourceX + 1, source.width - 1);
            const bool blendX = (targetX & 1) != 0;

            const auto grayAt = [&](int x, int y)
            {
                return static_cast<uint32_t>(source.pixels[
                    (static_cast<size_t>(y) * source.width + x) * kBytesPerPixel]);
            };

            uint32_t gray = grayAt(sourceX, sourceY);
            if (blendX)
            {
                gray = (gray + grayAt(nextX, sourceY) + 1) / 2;
            }
            if (blendY)
            {
                uint32_t lowerGray = grayAt(sourceX, nextY);
                if (blendX)
                {
                    lowerGray = (lowerGray + grayAt(nextX, nextY) + 1) / 2;
                }
                gray = (gray + lowerGray + 1) / 2;
            }

            const size_t targetOffset =
                (static_cast<size_t>(targetY) * targetWidth + targetX) * kBytesPerPixel;
            result.pixels[targetOffset] = static_cast<uint8_t>(gray);
            result.pixels[targetOffset + 1] = static_cast<uint8_t>(gray);
            result.pixels[targetOffset + 2] = static_cast<uint8_t>(gray);
            result.pixels[targetOffset + 3] = 0xFF;
        }
    }
    return result;
}

std::vector<BgraImage> CreateOcrCandidates(const BgraImage& original, uint32_t maximumDimension)
{
    std::vector<BgraImage> candidates;
    candidates.reserve(3);

    BgraImage grayscale = ConvertToGrayscale(original);
    if (original.width <= static_cast<int>(maximumDimension / kEnhancedScale) &&
        original.height <= static_cast<int>(maximumDimension / kEnhancedScale) &&
        original.width <= std::numeric_limits<int>::max() / kEnhancedScale &&
        original.height <= std::numeric_limits<int>::max() / kEnhancedScale)
    {
        BgraImage enhanced = grayscale;
        NormalizeGrayscaleContrast(enhanced);
        candidates.push_back(ScaleGrayscale2x(enhanced));
    }

    candidates.push_back(original);
    candidates.push_back(std::move(grayscale));
    return candidates;
}

winrt::Windows::Graphics::Imaging::SoftwareBitmap CreateSoftwareBitmap(const BgraImage& image)
{
    const auto bytes = winrt::array_view<const uint8_t>(image.pixels.data(), image.pixels.data() + image.pixels.size());
    const auto buffer = winrt::Windows::Security::Cryptography::CryptographicBuffer::CreateFromByteArray(bytes);
    return winrt::Windows::Graphics::Imaging::SoftwareBitmap::CreateCopyFromBuffer(
        buffer,
        winrt::Windows::Graphics::Imaging::BitmapPixelFormat::Bgra8,
        image.width,
        image.height,
        winrt::Windows::Graphics::Imaging::BitmapAlphaMode::Ignore);
}

std::wstring ReadTextFromResult(const winrt::Windows::Media::Ocr::OcrResult& result)
{
    std::wstring text;
    for (const auto& line : result.Lines())
    {
        if (!text.empty())
        {
            text += L"\r\n";
        }

        text += line.Text().c_str();
    }

    return text;
}

bool RecognizeBitmapTextOnCurrentThread(HBITMAP bitmap, std::wstring& text)
{
    text.clear();
    if (bitmap == nullptr)
    {
        return false;
    }

    bool recognized = false;
    bool apartmentInitialized = false;
    try
    {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        apartmentInitialized = true;

        auto ocrEngine = winrt::Windows::Media::Ocr::OcrEngine::TryCreateFromUserProfileLanguages();
        if (ocrEngine != nullptr)
        {
            BgraImage original;
            if (ReadBitmapPixels(bitmap, original))
            {
                const uint32_t maximumDimension =
                    winrt::Windows::Media::Ocr::OcrEngine::MaxImageDimension();
                const auto candidates = CreateOcrCandidates(original, maximumDimension);

                for (const auto& candidate : candidates)
                {
                    if (candidate.width > static_cast<int>(maximumDimension) ||
                        candidate.height > static_cast<int>(maximumDimension))
                    {
                        continue;
                    }

                    const auto softwareBitmap = CreateSoftwareBitmap(candidate);
                    const auto result = ocrEngine.RecognizeAsync(softwareBitmap).get();
                    std::wstring candidateText = ReadTextFromResult(result);
                    if (!candidateText.empty())
                    {
                        text = std::move(candidateText);
                        recognized = true;
                        break;
                    }
                }
            }
        }
    }
    catch (...)
    {
        recognized = false;
        text.clear();
    }

    if (apartmentInitialized)
    {
        winrt::clear_factory_cache();
        winrt::uninit_apartment();
    }
    return recognized;
}

bool RecognizeBitmapText(HBITMAP bitmap, std::wstring& text)
{
    text.clear();
    try
    {
        bool recognized = false;
        std::wstring recognizedText;

        std::thread worker([&]()
        {
            recognized = RecognizeBitmapTextOnCurrentThread(bitmap, recognizedText);
        });
        worker.join();

        text = std::move(recognizedText);
        return recognized;
    }
    catch (...)
    {
        text.clear();
        return false;
    }
}

PWSTR CopyTextForCaller(const std::wstring& text)
{
    const size_t byteCount = (text.size() + 1) * sizeof(wchar_t);
    auto* result = static_cast<PWSTR>(CoTaskMemAlloc(byteCount));
    if (result == nullptr)
    {
        return nullptr;
    }

    wcscpy_s(result, text.size() + 1, text.c_str());
    return result;
}
}

extern "C" __declspec(dllexport) BOOL WINAPI PrtScOcrRecognizeBitmapText(HBITMAP bitmap, PWSTR* recognizedText)
{
    if (recognizedText == nullptr)
    {
        return FALSE;
    }

    *recognizedText = nullptr;
    try
    {
        std::wstring text;
        if (!RecognizeBitmapText(bitmap, text))
        {
            return FALSE;
        }

        *recognizedText = CopyTextForCaller(text);
        return *recognizedText != nullptr;
    }
    catch (...)
    {
        *recognizedText = nullptr;
        return FALSE;
    }
}
