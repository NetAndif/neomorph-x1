#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

class UserWaveformEditor : public juce::Component
{
public:
    static constexpr int numSamples = 256;
    using WaveformArray = std::array<float, numSamples>;

    UserWaveformEditor (const WaveformArray& initialWave,
                        std::function<void (const WaveformArray&)> onChanged)
        : wave (initialWave), onWaveChanged (std::move (onChanged))
    {
        auto styleBtn = [] (juce::TextButton& btn)
        {
            btn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1a2230));
            btn.setColour (juce::TextButton::textColourOffId, juce::Colours::cyan);
        };

        for (auto* b : { &smoothBtn, &normalizeBtn, &rndBtn, &sineBtn, &clearBtn })
        {
            styleBtn (*b);
            addAndMakeVisible (*b);
        }

        smoothBtn.onClick    = [this] { applySmooth(); };
        normalizeBtn.onClick = [this] { applyNormalize(); };
        rndBtn.onClick       = [this] { applyRandom(); };
        sineBtn.onClick      = [this] { resetToSine(); };
        clearBtn.onClick     = [this] { clearWave(); };

        setSize (460, 250);
    }
  
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff0e131b));

        // Zeichenfläche
        g.setColour (juce::Colour (0xff161d29));
        g.fillRoundedRectangle (canvasBounds.toFloat(), 4.0f);

        // Nulllinie & dezentes Raster
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        const float midY = canvasBounds.getCentreY();
        g.drawHorizontalLine (static_cast<int> (midY),
                              static_cast<float> (canvasBounds.getX()),
                              static_cast<float> (canvasBounds.getRight()));

        for (int i = 1; i < 4; ++i)
        {
            const float x = canvasBounds.getX() + canvasBounds.getWidth() * (i / 4.0f);
            g.drawVerticalLine (static_cast<int> (x),
                                static_cast<float> (canvasBounds.getY()),
                                static_cast<float> (canvasBounds.getBottom()));
        }

        // Wellenform-Pfad
        juce::Path p;
        for (int i = 0; i < numSamples; ++i)
        {
            const float x = juce::jmap (static_cast<float> (i),
                                        0.0f, static_cast<float> (numSamples - 1),
                                        static_cast<float> (canvasBounds.getX()),
                                        static_cast<float> (canvasBounds.getRight()));
            const float y = juce::jmap (wave[static_cast<size_t> (i)],
                                        1.0f, -1.0f,
                                        static_cast<float> (canvasBounds.getY() + 6),
                                        static_cast<float> (canvasBounds.getBottom() - 6));

            if (i == 0) p.startNewSubPath (x, y);
            else        p.lineTo (x, y);
        }

        g.setColour (juce::Colours::cyan);
        g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

        // Rahmen
        g.setColour (juce::Colours::cyan.withAlpha (0.35f));
        g.drawRoundedRectangle (canvasBounds.toFloat(), 4.0f, 1.0f);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (12);
        auto btnRow = area.removeFromBottom (28);
        area.removeFromBottom (10);
        canvasBounds = area;

        const int gap = 8;
        const int btnW = (btnRow.getWidth() - gap * 3) / 5;
        smoothBtn.setBounds    (btnRow.removeFromLeft (btnW));
        btnRow.removeFromLeft (gap);
        normalizeBtn.setBounds (btnRow.removeFromLeft (btnW));
        btnRow.removeFromLeft (gap);
        rndBtn.setBounds      (btnRow.removeFromLeft (btnW));
        btnRow.removeFromLeft (gap);
        sineBtn.setBounds      (btnRow.removeFromLeft (btnW));
        btnRow.removeFromLeft (gap);
        clearBtn.setBounds     (btnRow);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! canvasBounds.contains (e.getPosition()))
            return;

        hasLastPoint = false;
        drawAt (e.getPosition());
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! hasLastPoint && ! canvasBounds.contains (e.getPosition()))
            return;

        drawAt (e.getPosition());
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        hasLastPoint = false;
    }

private:
    void drawAt (juce::Point<int> pos)
    {
        const int idx = juce::jlimit (0, numSamples - 1,
            static_cast<int> (std::round (juce::jmap (static_cast<float> (pos.x),
                                                      static_cast<float> (canvasBounds.getX()),
                                                      static_cast<float> (canvasBounds.getRight()),
                                                      0.0f, static_cast<float> (numSamples - 1)))));

        const float val = juce::jlimit (-1.0f, 1.0f,
            juce::jmap (static_cast<float> (pos.y),
                        static_cast<float> (canvasBounds.getY() + 6),
                        static_cast<float> (canvasBounds.getBottom() - 6),
                        1.0f, -1.0f));

        if (hasLastPoint && idx != lastIdx)
        {
            const int step = (idx > lastIdx) ? 1 : -1;
            const int dist = std::abs (idx - lastIdx);
            for (int k = 0; k <= dist; ++k)
            {
                const int cur = lastIdx + k * step;
                const float t = static_cast<float> (k) / static_cast<float> (dist);
                wave[static_cast<size_t> (cur)] = lastVal + t * (val - lastVal);
            }
        }
        else
        {
            wave[static_cast<size_t> (idx)] = val;
        }

        lastIdx = idx;
        lastVal = val;
        hasLastPoint = true;

        notifyChanged();
    }

    void applySmooth()
    {
        WaveformArray copy = wave;
        for (int i = 0; i < numSamples; ++i)
        {
            const int prev = (i - 1 + numSamples) % numSamples;
            const int next = (i + 1) % numSamples;
            wave[static_cast<size_t> (i)] = 0.25f * copy[static_cast<size_t> (prev)]
                                          + 0.50f * copy[static_cast<size_t> (i)]
                                          + 0.25f * copy[static_cast<size_t> (next)];
        }
        notifyChanged();
    }

    void applyNormalize()
    {
        float maxAbs = 0.0f;
        for (float s : wave)
            maxAbs = std::max (maxAbs, std::abs (s));

        if (maxAbs > 0.0001f)
        {
            for (float& s : wave)
                s /= maxAbs;
            notifyChanged();
        }
    }

    void applyRandom()
    {
        auto& rng = juce::Random::getSystemRandom();
        wave.fill (0.0f);

        // 4 zufällige Obertöne additiv überlagern
        const int numHarmonics = 4;
        for (int h = 1; h <= numHarmonics; ++h)
        {
            const float amp   = rng.nextFloat() * 0.8f / static_cast<float> (h);
            const float phase = rng.nextFloat() * juce::MathConstants<float>::twoPi;

            for (size_t i = 0; i < wave.size(); ++i)
            {
                const float t = static_cast<float> (i) / static_cast<float> (wave.size());
                wave[i] += amp * std::sin (t * juce::MathConstants<float>::twoPi * h + phase);
            }
        }
        applyNormalize();
        if (onWaveChanged) onWaveChanged (wave); repaint();
    }

    void resetToSine()
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float phase = static_cast<float> (i) / static_cast<float> (numSamples);
            wave[static_cast<size_t> (i)] = std::sin (phase * juce::MathConstants<float>::twoPi);
        }
        notifyChanged();
    }

    void clearWave()
    {
        wave.fill (0.0f);
        notifyChanged();
    }

    void notifyChanged()
    {
        repaint();
        if (onWaveChanged)
            onWaveChanged (wave);
    }

    WaveformArray wave;
    std::function<void (const WaveformArray&)> onWaveChanged;

    juce::Rectangle<int> canvasBounds;
    juce::TextButton smoothBtn    { "SMOOTH" };
    juce::TextButton normalizeBtn { "NORM" };
    juce::TextButton sineBtn      { "SINE" };
    juce::TextButton clearBtn     { "CLEAR" };
    juce::TextButton rndBtn { "RND" };

    bool hasLastPoint = false;
    int lastIdx = 0;
    float lastVal = 0.0f;
};
