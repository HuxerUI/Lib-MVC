#include <huxerui/mvc/controls.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace huxerui::mvc {

HxLabel::HxLabel(huxerui::StringVariant text, huxerui::TextRole role) : content_(std::move(text)), role_(role) {}

HxLabel::HxLabel(huxerui::AttributedText attributed_text, huxerui::TextRole role)
    : content_(std::move(attributed_text)), role_(role) {}

void HxLabel::SetText(huxerui::StringVariant text) {
  if (const auto* existing = std::get_if<huxerui::StringVariant>(&content_); existing && *existing == text) {
    return;
  }
  content_ = std::move(text);
  Invalidate();
}

void HxLabel::SetAttributedText(huxerui::AttributedText attributed_text) {
  if (const auto* existing = std::get_if<huxerui::AttributedText>(&content_);
      existing && *existing == attributed_text) {
    return;
  }
  content_ = std::move(attributed_text);
  Invalidate();
}

huxerui::StringVariant HxLabel::Text() const {
  if (const auto* text = std::get_if<huxerui::StringVariant>(&content_)) {
    return *text;
  }
  return {};
}

std::optional<huxerui::AttributedText> HxLabel::AttributedText() const {
  if (const auto* attributed = std::get_if<huxerui::AttributedText>(&content_)) {
    return *attributed;
  }
  return std::nullopt;
}

void HxLabel::SetRole(huxerui::TextRole role) {
  if (role_ == role) {
    return;
  }
  role_ = role;
  Invalidate();
}

void HxLabel::SetTextStyle(std::optional<huxerui::TextStyle> style) {
  if (style_ == style) {
    return;
  }
  style_ = std::move(style);
  Invalidate();
}

void HxLabel::SetTextColor(std::optional<huxerui::Color> color) {
  if (text_color_ == color) {
    return;
  }
  text_color_ = color;
  Invalidate();
}

void HxLabel::SetFontSize(std::optional<float> size) {
  if (font_size_ == size) {
    return;
  }
  font_size_ = size;
  Invalidate();
}

void HxLabel::SetShaping(std::optional<huxerui::TextShapingOptions> shaping) {
  if (shaping_ == shaping) {
    return;
  }
  shaping_ = std::move(shaping);
  Invalidate();
}

void HxLabel::SetTextAlign(huxerui::TextAlign align) {
  if (text_align_ == align) {
    return;
  }
  text_align_ = align;
  Invalidate();
}

void HxLabel::SetVerticalAlign(std::optional<huxerui::TextVerticalAlign> align) {
  if (vertical_align_ == align) {
    return;
  }
  vertical_align_ = align;
  Invalidate();
}

void HxLabel::SetLineLimit(std::optional<std::size_t> maximum) {
  if (maximum.has_value() && *maximum == 0) {
    throw std::invalid_argument("HuxerUI MVC HxLabel line limit must be greater than zero");
  }
  if (line_limit_ == maximum) {
    return;
  }
  line_limit_ = maximum;
  Invalidate();
}

void HxLabel::SetOverflow(huxerui::TextOverflow overflow) {
  if (overflow_ == overflow) {
    return;
  }
  overflow_ = overflow;
  Invalidate();
}

huxerui::View HxLabel::BuildView() {
  huxerui::Text text = std::holds_alternative<huxerui::AttributedText>(content_)
                           ? huxerui::Text(std::get<huxerui::AttributedText>(content_), role_)
                           : huxerui::Text(std::get<huxerui::StringVariant>(content_), role_);

  if (style_) {
    text = std::move(text).Style(*style_);
  }
  if (shaping_) {
    text = std::move(text).Shaping(*shaping_);
  }
  text = std::move(text).Align(text_align_);
  if (vertical_align_) {
    text = std::move(text).VerticalAlign(*vertical_align_);
  }
  if (line_limit_) {
    text = std::move(text).LineLimit(*line_limit_);
  }
  text = std::move(text).Overflow(overflow_);

  huxerui::View view = std::move(text);
  if (text_color_) {
    view = std::move(view).With(huxerui::Foreground{*text_color_});
  }
  if (font_size_) {
    view = std::move(view).With(huxerui::FontSize{*font_size_});
  }
  return view;
}

HxImageView::HxImageView(huxerui::ImageVariant image) : source_(std::move(image)) {}

HxImageView::HxImageView(std::shared_ptr<huxerui::ExternalTexture> texture) : source_(std::move(texture)) {}

void HxImageView::SetImage(huxerui::ImageVariant image) {
  source_ = std::move(image);
  Invalidate();
}

void HxImageView::SetTexture(std::shared_ptr<huxerui::ExternalTexture> texture) {
  source_ = std::move(texture);
  Invalidate();
}

void HxImageView::ClearImage() {
  if (std::holds_alternative<std::monostate>(source_)) {
    return;
  }
  source_ = std::monostate{};
  Invalidate();
}

void HxImageView::SetFit(huxerui::ImageFit fit) {
  if (fit_ == fit) {
    return;
  }
  fit_ = fit;
  Invalidate();
}

void HxImageView::SetAlignment(huxerui::HorizontalAlignment horizontal, huxerui::VerticalAlignment vertical) {
  const auto next = std::make_pair(horizontal, vertical);
  if (alignment_ == next) {
    return;
  }
  alignment_ = next;
  Invalidate();
}

void HxImageView::SetSampling(std::optional<huxerui::ImageSampling> sampling) {
  if (sampling_ == sampling) {
    return;
  }
  sampling_ = sampling;
  Invalidate();
}

void HxImageView::SetTint(std::optional<huxerui::Color> tint) {
  if (tint_ == tint) {
    return;
  }
  tint_ = tint;
  Invalidate();
}

huxerui::View HxImageView::BuildView() {
  if (std::holds_alternative<std::monostate>(source_)) {
    return {};
  }
  huxerui::Image image = std::holds_alternative<huxerui::ImageVariant>(source_)
                             ? huxerui::Image(std::get<huxerui::ImageVariant>(source_))
                             : huxerui::Image(std::get<std::shared_ptr<huxerui::ExternalTexture>>(source_));
  if (fit_) {
    image = std::move(image).Fit(*fit_);
  }
  if (alignment_) {
    image = std::move(image).Align(alignment_->first, alignment_->second);
  }
  if (sampling_) {
    image = std::move(image).Sampling(*sampling_);
  }
  if (tint_) {
    image = std::move(image).Tint(*tint_);
  }
  return image;
}

HxCanvasView::HxCanvasView(huxerui::CanvasPainter painter) : painter_(std::move(painter)) {}

void HxCanvasView::SetPainter(huxerui::CanvasPainter painter) {
  painter_ = std::move(painter);
  Invalidate();
}

void HxCanvasView::Redraw() {
  Invalidate();
}

huxerui::View HxCanvasView::BuildView() {
  if (!painter_) {
    return huxerui::Canvas([](huxerui::PaintContext&, huxerui::Size) {});
  }
  return huxerui::Canvas(painter_);
}

HxButton::HxButton(huxerui::StringVariant label) : label_(std::move(label)) {}

void HxButton::SetLabel(huxerui::StringVariant label) {
  if (label_ == label) {
    return;
  }
  label_ = std::move(label);
  Invalidate();
}

huxerui::View HxButton::BuildView() {
  return huxerui::Button(label_);
}

HxIconButton::HxIconButton(huxerui::ImageVariant icon, huxerui::StringVariant semantic_label)
    : icon_(std::move(icon)), semantic_label_(std::move(semantic_label)) {}

void HxIconButton::SetIcon(huxerui::ImageVariant icon) {
  icon_ = std::move(icon);
  Invalidate();
}

void HxIconButton::SetSemanticLabel(huxerui::StringVariant semantic_label) {
  if (semantic_label_ == semantic_label) {
    return;
  }
  semantic_label_ = std::move(semantic_label);
  Invalidate();
}

huxerui::View HxIconButton::BuildView() {
  return huxerui::IconButton(icon_, semantic_label_);
}

HxChip::HxChip(huxerui::StringVariant label, std::optional<bool> selected)
    : label_(std::move(label)), selected_(selected) {}

HxChip::HxChip(huxerui::ImageVariant icon, huxerui::StringVariant label, std::optional<bool> selected)
    : label_(std::move(label)), icon_(std::move(icon)), selected_(selected) {}

void HxChip::SetLabel(huxerui::StringVariant label) {
  if (label_ == label) {
    return;
  }
  label_ = std::move(label);
  Invalidate();
}

void HxChip::SetIcon(std::optional<huxerui::ImageVariant> icon) {
  icon_ = std::move(icon);
  Invalidate();
}

void HxChip::SetSelected(std::optional<bool> selected) {
  if (selected_ == selected) {
    return;
  }
  selected_ = selected;
  Invalidate();
}

void HxChip::SetOnChanged(std::function<void(bool)> handler) {
  on_changed_ = std::move(handler);
  Invalidate();
}

huxerui::View HxChip::BuildView() {
  huxerui::Chip chip = [&]() {
    if (icon_ && selected_) {
      return huxerui::Chip(*icon_, label_, *selected_);
    }
    if (icon_) {
      return huxerui::Chip(*icon_, label_);
    }
    if (selected_) {
      return huxerui::Chip(label_, *selected_);
    }
    return huxerui::Chip(label_);
  }();

  if (selected_.has_value()) {
    HxWeak<HxChip> weak_self = WeakFromThis<HxChip>();
    chip = std::move(chip).OnChanged([weak_self](bool next) {
      auto self = weak_self.lock();
      if (!self) {
        return;
      }
      if (self->selected_ == next) {
        return;
      }
      self->selected_ = next;
      self->Invalidate();
      if (self->on_changed_) {
        self->on_changed_(next);
      }
    });
  }
  return chip;
}

HxTextField::HxTextField(std::string text)
    : value_(text.empty() ? huxerui::TextEditingValue{} : huxerui::TextEditingValue::FromText(std::move(text))) {}

void HxTextField::SetText(std::string text) {
  SetEditingValue(huxerui::TextEditingValue::FromText(std::move(text)));
}

void HxTextField::SetEditingValue(huxerui::TextEditingValue value) {
  if (value_ == value) {
    return;
  }
  value_ = std::move(value);
  Invalidate();
}

void HxTextField::SetLabel(huxerui::StringVariant label) {
  if (label_ == label) {
    return;
  }
  label_ = std::move(label);
  Invalidate();
}

void HxTextField::SetPlaceholder(huxerui::StringVariant placeholder) {
  if (placeholder_ == placeholder) {
    return;
  }
  placeholder_ = std::move(placeholder);
  Invalidate();
}

void HxTextField::SetLeadingIcon(std::optional<huxerui::ImageVariant> icon) {
  leading_icon_ = std::move(icon);
  Invalidate();
}

void HxTextField::SetTrailingIcon(std::optional<huxerui::ImageVariant> icon) {
  trailing_icon_ = std::move(icon);
  trailing_icon_semantic_label_.reset();
  Invalidate();
}

void HxTextField::SetTrailingActionIcon(huxerui::ImageVariant icon, huxerui::StringVariant semantic_label) {
  trailing_icon_ = std::move(icon);
  trailing_icon_semantic_label_ = std::move(semantic_label);
  Invalidate();
}

void HxTextField::SetVariant(std::optional<huxerui::TextFieldVariant> variant) {
  if (variant_ == variant) {
    return;
  }
  variant_ = variant;
  Invalidate();
}

void HxTextField::SetLineLimits(huxerui::TextFieldLineLimits limits) {
  if (line_limits_ == limits) {
    return;
  }
  line_limits_ = limits;
  input_configuration_.multiline = limits.IsMultiline();
  Invalidate();
}

void HxTextField::SetShaping(huxerui::TextShapingOptions shaping) {
  if (shaping_ == shaping) {
    return;
  }
  shaping_ = std::move(shaping);
  Invalidate();
}

void HxTextField::SetTextAlign(huxerui::TextAlign align) {
  if (text_align_ == align) {
    return;
  }
  text_align_ = align;
  Invalidate();
}

void HxTextField::SetVerticalAlign(std::optional<huxerui::TextVerticalAlign> align) {
  if (vertical_align_ == align) {
    return;
  }
  vertical_align_ = align;
  Invalidate();
}

void HxTextField::SetMaxLength(std::optional<std::size_t> max_length) {
  if (max_length_ == max_length) {
    return;
  }
  max_length_ = max_length;
  Invalidate();
}

void HxTextField::SetValidation(huxerui::ValidationResult validation) {
  if (validation_ == validation) {
    return;
  }
  validation_ = std::move(validation);
  Invalidate();
}

void HxTextField::SetSecure(bool secure) {
  if (input_configuration_.secure == secure) {
    return;
  }
  input_configuration_.secure = secure;
  Invalidate();
}

void HxTextField::SetReadOnly(bool read_only) {
  if (input_configuration_.read_only == read_only) {
    return;
  }
  input_configuration_.read_only = read_only;
  Invalidate();
}

void HxTextField::SetInputConfiguration(huxerui::TextInputConfiguration configuration) {
  if (input_configuration_ == configuration) {
    return;
  }
  input_configuration_ = configuration;
  Invalidate();
}

void HxTextField::SetInputFilter(std::function<bool(const huxerui::TextEditingValue&)> filter) {
  input_filter_ = std::move(filter);
}

void HxTextField::SetOnTextChanged(std::function<void(const std::string&)> handler) {
  on_text_changed_ = std::move(handler);
  Invalidate();
}

void HxTextField::SetOnEditingValueChanged(std::function<void(const huxerui::TextEditingValue&)> handler) {
  on_editing_value_changed_ = std::move(handler);
  Invalidate();
}

void HxTextField::SetOnSubmitted(std::function<void()> handler) {
  on_submitted_ = std::move(handler);
  Invalidate();
}

void HxTextField::SetOnTrailingIconClick(std::function<void()> handler) {
  on_trailing_icon_click_ = std::move(handler);
  Invalidate();
}

huxerui::View HxTextField::BuildView() {
  huxerui::TextField field(value_);
  field = std::move(field)
              .Label(label_)
              .Placeholder(placeholder_)
              .InputConfiguration(input_configuration_)
              .LineLimits(line_limits_)
              .Shaping(shaping_)
              .Align(text_align_)
              .Validation(validation_);

  if (input_configuration_.secure) {
    field = std::move(field).Secure(true);
  }
  if (variant_) {
    field = std::move(field).Variant(*variant_);
  }
  if (vertical_align_) {
    field = std::move(field).VerticalAlign(*vertical_align_);
  }
  if (max_length_) {
    field = std::move(field).MaxLength(*max_length_);
  }
  if (leading_icon_) {
    field = std::move(field).LeadingIcon(*leading_icon_);
  }
  if (trailing_icon_) {
    if (trailing_icon_semantic_label_) {
      field = std::move(field).TrailingIcon(*trailing_icon_, *trailing_icon_semantic_label_);
    } else {
      field = std::move(field).TrailingIcon(*trailing_icon_);
    }
  }

  HxWeak<HxTextField> weak_self = WeakFromThis<HxTextField>();
  field = std::move(field).OnChanged([weak_self](const huxerui::TextEditingValue& next) {
    auto self = weak_self.lock();
    if (!self) {
      return;
    }
    if (self->input_filter_ && !self->input_filter_(next)) {
      return;
    }
    if (self->value_ == next) {
      return;
    }
    const bool text_changed = self->value_.text != next.text;
    self->value_ = next;
    self->Invalidate();
    if (self->on_editing_value_changed_) {
      self->on_editing_value_changed_(self->value_);
    }
    if (text_changed && self->on_text_changed_) {
      self->on_text_changed_(self->value_.text);
    }
  });

  if (on_submitted_) {
    field = std::move(field).OnSubmitted(on_submitted_);
  }
  if (on_trailing_icon_click_) {
    field = std::move(field).OnTrailingIconClick(on_trailing_icon_click_);
  }
  return field;
}

HxSwitch::HxSwitch(bool checked) : checked_(checked) {}

HxSwitch::HxSwitch(huxerui::StringVariant label, bool checked) : label_(std::move(label)), checked_(checked) {}

void HxSwitch::SetChecked(bool checked) {
  if (checked_ == checked) {
    return;
  }
  checked_ = checked;
  Invalidate();
}

void HxSwitch::SetLabel(std::optional<huxerui::StringVariant> label) {
  if (label_ == label) {
    return;
  }
  label_ = std::move(label);
  Invalidate();
}

void HxSwitch::SetOnChanged(std::function<void(bool)> handler) {
  on_changed_ = std::move(handler);
  Invalidate();
}

huxerui::View HxSwitch::BuildView() {
  huxerui::Switch sw = label_ ? huxerui::Switch(*label_, checked_) : huxerui::Switch(checked_);
  HxWeak<HxSwitch> weak_self = WeakFromThis<HxSwitch>();
  return std::move(sw).OnChanged([weak_self](bool next) {
    auto self = weak_self.lock();
    if (!self || self->checked_ == next) {
      return;
    }
    self->checked_ = next;
    self->Invalidate();
    if (self->on_changed_) {
      self->on_changed_(next);
    }
  });
}

HxCheckbox::HxCheckbox(bool checked) : checked_(checked) {}

HxCheckbox::HxCheckbox(huxerui::StringVariant label, bool checked) : label_(std::move(label)), checked_(checked) {}

void HxCheckbox::SetChecked(bool checked) {
  if (checked_ == checked) {
    return;
  }
  checked_ = checked;
  Invalidate();
}

void HxCheckbox::SetLabel(std::optional<huxerui::StringVariant> label) {
  if (label_ == label) {
    return;
  }
  label_ = std::move(label);
  Invalidate();
}

void HxCheckbox::SetOnChanged(std::function<void(bool)> handler) {
  on_changed_ = std::move(handler);
  Invalidate();
}

huxerui::View HxCheckbox::BuildView() {
  huxerui::Checkbox checkbox = label_ ? huxerui::Checkbox(*label_, checked_) : huxerui::Checkbox(checked_);
  HxWeak<HxCheckbox> weak_self = WeakFromThis<HxCheckbox>();
  return std::move(checkbox).OnChanged([weak_self](bool next) {
    auto self = weak_self.lock();
    if (!self || self->checked_ == next) {
      return;
    }
    self->checked_ = next;
    self->Invalidate();
    if (self->on_changed_) {
      self->on_changed_(next);
    }
  });
}

HxRadioButton::HxRadioButton(bool selected) : selected_(selected) {}

HxRadioButton::HxRadioButton(huxerui::StringVariant label, bool selected)
    : label_(std::move(label)), selected_(selected) {}

void HxRadioButton::SetSelected(bool selected) {
  if (selected_ == selected) {
    return;
  }
  selected_ = selected;
  Invalidate();
}

void HxRadioButton::SetLabel(std::optional<huxerui::StringVariant> label) {
  if (label_ == label) {
    return;
  }
  label_ = std::move(label);
  Invalidate();
}

void HxRadioButton::SetOnChanged(std::function<void(bool)> handler) {
  on_changed_ = std::move(handler);
  Invalidate();
}

huxerui::View HxRadioButton::BuildView() {
  huxerui::RadioButton radio = label_ ? huxerui::RadioButton(*label_, selected_) : huxerui::RadioButton(selected_);
  HxWeak<HxRadioButton> weak_self = WeakFromThis<HxRadioButton>();
  return std::move(radio).OnChanged([weak_self](bool next) {
    auto self = weak_self.lock();
    if (!self) {
      return;
    }
    const bool changed = self->selected_ != next;
    if (changed) {
      self->selected_ = next;
      self->Invalidate();
    }
    if (self->on_changed_) {
      self->on_changed_(next);
    }
  });
}

HxSlider::HxSlider(float value, float minimum, float maximum) : value_(value), minimum_(minimum), maximum_(maximum) {
  if (!std::isfinite(minimum) || !std::isfinite(maximum) || minimum >= maximum) {
    throw std::invalid_argument("HuxerUI MVC HxSlider range requires finite minimum < maximum");
  }
  if (!std::isfinite(value)) {
    throw std::invalid_argument("HuxerUI MVC HxSlider value must be finite");
  }
}

void HxSlider::SetValue(float value) {
  if (!std::isfinite(value)) {
    throw std::invalid_argument("HuxerUI MVC HxSlider value must be finite");
  }
  if (value_ == value) {
    return;
  }
  value_ = value;
  Invalidate();
}

void HxSlider::SetRange(float minimum, float maximum) {
  if (!std::isfinite(minimum) || !std::isfinite(maximum) || minimum >= maximum) {
    throw std::invalid_argument("HuxerUI MVC HxSlider range requires finite minimum < maximum");
  }
  if (minimum_ == minimum && maximum_ == maximum) {
    return;
  }
  minimum_ = minimum;
  maximum_ = maximum;
  Invalidate();
}

void HxSlider::SetStep(std::optional<float> step) {
  if (step.has_value() && (!std::isfinite(*step) || *step <= 0.0F)) {
    throw std::invalid_argument("HuxerUI MVC HxSlider step must be finite and positive");
  }
  if (step_ == step) {
    return;
  }
  step_ = step;
  Invalidate();
}

void HxSlider::SetOnChanged(std::function<void(float)> handler) {
  on_changed_ = std::move(handler);
  Invalidate();
}

void HxSlider::SetOnStarted(std::function<void(float)> handler) {
  on_started_ = std::move(handler);
  Invalidate();
}

void HxSlider::SetOnCommitted(std::function<void(float)> handler) {
  on_committed_ = std::move(handler);
  Invalidate();
}

void HxSlider::SetOnCanceled(std::function<void()> handler) {
  on_canceled_ = std::move(handler);
  Invalidate();
}

huxerui::View HxSlider::BuildView() {
  huxerui::Slider slider = huxerui::Slider(value_).Range(minimum_, maximum_);
  if (step_) {
    slider = std::move(slider).Step(*step_);
  }

  HxWeak<HxSlider> weak_self = WeakFromThis<HxSlider>();
  slider = std::move(slider).OnChanged([weak_self](float next) {
    auto self = weak_self.lock();
    if (!self || self->value_ == next) {
      return;
    }
    self->value_ = next;
    self->Invalidate();
    if (self->on_changed_) {
      self->on_changed_(next);
    }
  });
  if (on_started_) {
    slider = std::move(slider).OnStarted(on_started_);
  }
  if (on_committed_) {
    slider = std::move(slider).OnCommitted(on_committed_);
  }
  if (on_canceled_) {
    slider = std::move(slider).OnCanceled(on_canceled_);
  }
  return slider;
}

HxSegmentedControl::HxSegmentedControl(std::vector<huxerui::StringVariant> labels, std::size_t selected_index)
    : selected_index_(selected_index) {
  items_.reserve(labels.size());
  for (auto& label : labels) {
    items_.emplace_back(std::move(label));
  }
}

HxSegmentedControl::HxSegmentedControl(std::vector<huxerui::SegmentedButtonItem> items, std::size_t selected_index)
    : items_(std::move(items)), selected_index_(selected_index) {}

void HxSegmentedControl::SetLabels(std::vector<huxerui::StringVariant> labels) {
  std::vector<huxerui::SegmentedButtonItem> next;
  next.reserve(labels.size());
  for (auto& label : labels) {
    next.emplace_back(std::move(label));
  }
  SetItems(std::move(next));
}

void HxSegmentedControl::SetItems(std::vector<huxerui::SegmentedButtonItem> items) {
  items_ = std::move(items);
  if (!items_.empty() && selected_index_ >= items_.size()) {
    selected_index_ = items_.size() - 1;
  }
  Invalidate();
}

void HxSegmentedControl::SetSelectedIndex(std::size_t index) {
  if (selected_index_ == index) {
    return;
  }
  selected_index_ = index;
  Invalidate();
}

void HxSegmentedControl::SetOnChanged(std::function<void(std::size_t)> handler) {
  on_changed_ = std::move(handler);
  Invalidate();
}

huxerui::View HxSegmentedControl::BuildView() {
  if (items_.empty()) {
    return {};
  }
  const std::size_t clamped = std::min(selected_index_, items_.size() - 1);
  HxWeak<HxSegmentedControl> weak_self = WeakFromThis<HxSegmentedControl>();
  return huxerui::SegmentedButton(items_, clamped).OnChanged([weak_self](std::size_t next) {
    auto self = weak_self.lock();
    if (!self || self->selected_index_ == next) {
      return;
    }
    self->selected_index_ = next;
    self->Invalidate();
    if (self->on_changed_) {
      self->on_changed_(next);
    }
  });
}

HxSelect::HxSelect(std::vector<huxerui::StringVariant> options, std::size_t selected_index)
    : options_(std::move(options)), selected_index_(selected_index) {}

void HxSelect::SetOptions(std::vector<huxerui::StringVariant> options) {
  options_ = std::move(options);
  if (!options_.empty() && selected_index_ >= options_.size()) {
    selected_index_ = options_.size() - 1;
  }
  Invalidate();
}

void HxSelect::SetSelectedIndex(std::size_t index) {
  if (selected_index_ == index) {
    return;
  }
  selected_index_ = index;
  Invalidate();
}

void HxSelect::SetLabel(huxerui::StringVariant label) {
  if (label_ == label) {
    return;
  }
  label_ = std::move(label);
  Invalidate();
}

void HxSelect::SetValidation(huxerui::ValidationResult validation) {
  if (validation_ == validation) {
    return;
  }
  validation_ = std::move(validation);
  Invalidate();
}

void HxSelect::SetOnChanged(std::function<void(std::size_t)> handler) {
  on_changed_ = std::move(handler);
  Invalidate();
}

void HxSelect::SetOnExpandedChanged(std::function<void(bool)> handler) {
  on_expanded_changed_ = std::move(handler);
  Invalidate();
}

huxerui::View HxSelect::BuildView() {
  if (options_.empty()) {
    return {};
  }
  const std::size_t clamped = std::min(selected_index_, options_.size() - 1);
  HxWeak<HxSelect> weak_self = WeakFromThis<HxSelect>();
  huxerui::Select select =
      huxerui::Select(options_, clamped, [](const huxerui::StringVariant& option) { return huxerui::Text(option); })
          .Label(label_)
          .Validation(validation_)
          .OnChanged([weak_self](std::size_t next) {
            auto self = weak_self.lock();
            if (!self || self->selected_index_ == next) {
              return;
            }
            self->selected_index_ = next;
            self->Invalidate();
            if (self->on_changed_) {
              self->on_changed_(next);
            }
          });
  if (on_expanded_changed_) {
    select = std::move(select).OnExpandedChanged(on_expanded_changed_);
  }
  return select;
}

HxProgressBar::HxProgressBar(std::optional<float> progress) : progress_(progress) {}

void HxProgressBar::SetProgress(std::optional<float> progress) {
  if (progress_ == progress) {
    return;
  }
  progress_ = progress;
  Invalidate();
}

huxerui::View HxProgressBar::BuildView() {
  return progress_ ? huxerui::ProgressBar(*progress_) : huxerui::ProgressBar();
}

HxProgressCircle::HxProgressCircle(std::optional<float> progress) : progress_(progress) {}

void HxProgressCircle::SetProgress(std::optional<float> progress) {
  if (progress_ == progress) {
    return;
  }
  progress_ = progress;
  Invalidate();
}

huxerui::View HxProgressCircle::BuildView() {
  return progress_ ? huxerui::ProgressCircle(*progress_) : huxerui::ProgressCircle();
}

} // namespace huxerui::mvc
