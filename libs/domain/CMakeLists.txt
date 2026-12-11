add_library(ft_domain STATIC
    include/ft/domain/MarketModels.h
    include/ft/domain/Command.h
    include/ft/domain/Indicators.h
    include/ft/domain/Logger.h
    src/CommandParser.cpp
    src/Indicators.cpp
    src/Logger.cpp
)

target_include_directories(ft_domain
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(ft_domain PUBLIC cxx_std_20)
