#pragma once

#include <memory>

#include "App.g.h"

class TrainerWindow;

namespace winrt::ReaperTrainer::implementation
{
    class App : public AppT<App>
    {
        public:
        // Lifecycle
        App();
        ~App();

        // WinUI lifecycle event
        void OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const& args);

        private:
        std::unique_ptr<::TrainerWindow> trainerWindow_;
    };
}

namespace winrt::ReaperTrainer::factory_implementation
{
    struct App : AppT<App, implementation::App>
    {
    };
}
