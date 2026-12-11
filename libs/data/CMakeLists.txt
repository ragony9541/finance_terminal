add_library(ft_data STATIC
    include/ft/data/MarketDataService.h
    src/YahooProvider.h
    src/YahooProvider.cpp
    src/YahooStreamClient.h
    src/YahooStreamClient.cpp
    src/BinanceProvider.h
    src/BinanceProvider.cpp
    src/BinanceStreamClient.h
    src/BinanceStreamClient.cpp
    src/FinancialJuiceProvider.h
    src/FinancialJuiceProvider.cpp
    src/FredProvider.h
    src/FredProvider.cpp
    src/SecEdgarProvider.h
    src/SecEdgarProvider.cpp
    src/MarketDataService.cpp
)

target_include_directories(ft_data
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(ft_data
    PUBLIC
        ft_domain
        Qt6::Core
    PRIVATE
        Qt6::Network
        Qt6::WebSockets
)

target_compile_features(ft_data PUBLIC cxx_std_20)
