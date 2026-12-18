#include <string>

#include <huxerui/mvc.h>

using namespace huxerui;
using namespace huxerui::mvc;

namespace {

class CounterController final : public HxViewController {
protected:
  void ViewDidLoad() override {
    auto root = HxMake<HxVStack>(14.0F);
    SetView(root);
    root->SetPadding(24.0F);
    root->SetCrossAlignment(CrossAxisAlignment::Stretch);

    root->Emplace<HxLabel>("HuxerUI Lib-MVC Quickstart", TextRole::Title);
    count_label_ = root->Emplace<HxLabel>("Count: 0");

    auto actions = root->Emplace<HxHStack>(8.0F);
    auto dec = actions->Emplace<HxButton>("-1");
    dec->SetOnClick(this, &CounterController::Decrement);

    auto inc = actions->Emplace<HxButton>("+1");
    inc->SetOnClick(this, &CounterController::Increment);

    auto reset = actions->Emplace<HxButton>("Reset");
    reset->SetOnClick(this, &CounterController::Reset);

    auto name_field = root->Emplace<HxTextField>();
    name_field->SetLabel("Your Name");
    name_field->SetPlaceholder("Type your name...");
    greeting_label_ = root->Emplace<HxLabel>("Hello, HuxerUI MVC!");
    name_field->SetOnTextChanged(this, [](CounterController& self, const std::string& name) {
      self.greeting_label_->SetText(name.empty() ? "Hello, HuxerUI MVC!" : "Hello, " + name + "!");
    });
  }

private:
  void Increment() {
    ++count_;
    RefreshCount();
  }

  void Decrement() {
    --count_;
    RefreshCount();
  }

  void Reset() {
    count_ = 0;
    RefreshCount();
  }

  void RefreshCount() {
    count_label_->SetText("Count: " + std::to_string(count_));
  }

  int count_ = 0;
  HxRef<HxLabel> count_label_;
  HxRef<HxLabel> greeting_label_;
};

} // namespace

const HxApplication application = HxApplication::Make<CounterController>({
    .window = {
        .title = "Lib-MVC Quickstart",
        .initial_size = {480.0F, 340.0F},
    },
});
