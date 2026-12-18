#pragma once

/// @file
/// @brief Umbrella header for HuxerUI::MVC, an imperative C++20 OOP UI framework built on HuxerUI Core.
///
/// Include <huxerui/mvc.h> and link HuxerUI::MVC (or import huxerui.mvc in C++ modules builds). Consumer applications
/// do not require hcg composable codegen or [[huxerui::composable]] annotations. Every HxView owns an isolated
/// huxerui::Scope for fine-grained local recomposition, supports safe pre-mount property mutation and action queuing,
/// and interoperates bidirectionally with declarative HuxerUI views and modifiers.

#include <huxerui/mvc/object.h>
#include <huxerui/mvc/task_bag.h>
#include <huxerui/mvc/view.h>
#include <huxerui/mvc/layouts.h>
#include <huxerui/mvc/controls.h>
#include <huxerui/mvc/list_view.h>
#include <huxerui/mvc/overlay.h>
#include <huxerui/mvc/view_controller.h>
#include <huxerui/mvc/navigation.h>
#include <huxerui/mvc/app.h>
