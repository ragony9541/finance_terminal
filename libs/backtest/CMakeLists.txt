add_library(ft_backtest STATIC
    include/ft/backtest/IStrategy.h
    include/ft/backtest/BacktestEngine.h
    src/Strategies.cpp
    src/BacktestEngine.cpp
)

target_include_directories(ft_backtest
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(ft_backtest
    PUBLIC
        ft_domain
)

target_compile_features(ft_backtest PUBLIC cxx_std_20)
