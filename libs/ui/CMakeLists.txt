add_library(ft_ui STATIC
    include/ft/ui/Theme.h
    include/ft/ui/CommandBar.h
    include/ft/ui/ChartWidget.h
    include/ft/ui/BacktestWidget.h
    include/ft/ui/Panels.h
    include/ft/ui/WatchlistWidget.h
    include/ft/ui/TerminalWindow.h
    src/Theme.cpp
    src/CommandBar.cpp
    src/ChartWidget.cpp
    src/BacktestWidget.cpp
    src/Panels.cpp
    src/WatchlistWidget.cpp
    src/TerminalWindow.cpp
)

target_include_directories(ft_ui
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(ft_ui
    PUBLIC
        ft_domain
        Qt6::Widgets
)

target_compile_features(ft_ui PUBLIC cxx_std_20)
