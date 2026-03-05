cmake_minimum_required( VERSION 3.21 )

project( variform
	VERSION 1.0
	LANGUAGES CXX
)

set( CMAKE_EXPORT_COMPILE_COMMANDS on )

set( CMAKE_CXX_STANDARD_REQUIRED on )
set( CMAKE_CXX_STANDARD 23 )

if( NOT TARGET meta )
	add_subdirectory( ${PROJECT_SOURCE_DIR}/external/meta )
endif()

if( NOT TARGET common )
	add_subdirectory( ${PROJECT_SOURCE_DIR}/external/common )
endif()


# define the library sources
file( GLOB_RECURSE SOURCES
	CONFIGURE_DEPENDS
		"${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
		"${CMAKE_CURRENT_SOURCE_DIR}/src/**/*.cpp"
)

message( STATUS "Current Source Dir: ${CMAKE_CURRENT_SOURCE_DIR}" )

message( STATUS "Sources: ${SOURCES}" )

add_library( ${PROJECT_NAME}
	STATIC
		${SOURCES}
)

target_include_directories( ${PROJECT_NAME}
	PUBLIC
	  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

message( STATUS "Includes: ${TARGET_INCLUDE_DIRECTORIES}" )

target_link_libraries( ${PROJECT_NAME}
	PUBLIC
		meta
		common
)

# Build tests if this is the root level project
set( BUILD_TESTING_DEFAULT ${PROJECT_IS_TOP_LEVEL} )
option( BUILD_TESTING "Build tests" ${BUILD_TESTING_DEFAULT} )

if( BUILD_TESTING )
	message( STATUS "Building Tests." )

	include( CTest )

	find_package( GTest REQUIRED )

	# define the test sources
	file( GLOB_RECURSE TEST_SOURCES
		CONFIGURE_DEPENDS
			"${CMAKE_CURRENT_SOURCE_DIR}/test/*.cpp"
			"${CMAKE_CURRENT_SOURCE_DIR}/test/**/*.cpp"
	)

	add_executable( ${PROJECT_NAME}_tests
			${TEST_SOURCES}
	)

	target_link_libraries( ${PROJECT_NAME}_tests
		PRIVATE
	  		GTest::gtest_main
			${PROJECT_NAME}
	)

	include( GoogleTest )

	gtest_discover_tests( ${PROJECT_NAME}_tests
		PROPERTIES
			TIMEOUT 10
	)
endif()
