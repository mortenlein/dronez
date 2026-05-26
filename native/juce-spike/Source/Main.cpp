/**
 * Main.cpp — Dronez JUCE spike entry point.
 *
 * Standard JUCE standalone application boilerplate.
 * Creates a DocumentWindow that owns the MainComponent.
 */

#include <JuceHeader.h>
#include "MainComponent.h"

class DronezSpikeApplication  : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName()    override { return "Dronez Spike"; }
    const juce::String getApplicationVersion() override { return "0.1.0"; }
    bool moreThanOneInstanceAllowed()          override { return false; }

    void initialise (const juce::String&) override
    {
        mainWindow.reset (new MainWindow ("Dronez Spike", new MainComponent(), *this));
    }

    void shutdown()             override { mainWindow.reset(); }
    void systemRequestedQuit()  override { quit(); }

    // ── Main window ────────────────────────────────────────────────────────
    class MainWindow  : public juce::DocumentWindow
    {
    public:
        MainWindow (const juce::String& name,
                    juce::Component*   content,
                    JUCEApplication&   app)
            : DocumentWindow (name,
                              juce::Desktop::getInstance().getDefaultLookAndFeel()
                                  .findColour (juce::ResizableWindow::backgroundColourId),
                              DocumentWindow::allButtons),
              ownerApp (app)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (content, true);
            setResizable (true, true);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }

        void closeButtonPressed() override { ownerApp.systemRequestedQuit(); }

    private:
        JUCEApplication& ownerApp;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
    };

private:
    std::unique_ptr<MainWindow> mainWindow;
};

START_JUCE_APPLICATION (DronezSpikeApplication)
