qt_add_executable(FinanceTerminal
    src/AppController.h
    src/AppController.cpp
    src/main.cpp
)

target_link_libraries(FinanceTerminal
    PRIVATE
        ft_domain
        ft_backtest
        ft_data
        ft_ui
        Qt6::Widgets
)

set_target_properties(FinanceTerminal PROPERTIES
    WIN32_EXECUTABLE TRUE
)
