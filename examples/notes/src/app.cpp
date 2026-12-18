#include <huxerui/mvc.h>

#include "notes_controller.h"

const huxerui::mvc::HxApplication application = huxerui::mvc::HxApplication::Make<notes_example::NotesController>({
    .window = {
        .title = "MVC Notes",
        .initial_size = {920.0F, 620.0F},
    },
});
