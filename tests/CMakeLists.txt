add_executable(ft_unit_tests
    test_core.cpp
)

target_link_libraries(ft_unit_tests
    PRIVATE
        ft_domain
        ft_backtest
)

add_test(NAME FinanceTerminalCoreTests COMMAND ft_unit_tests)
