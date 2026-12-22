# this might be nested inside my fnal-personal project
if (NOT DEFINED CMAKE_MINIMUM_REQUIRED_VERSION)
	cmake_minimum_required(VERSION 3.22)
endif()

if (NOT DEFINED PROJECT_NAME)
	project(lbl-extrap-cafana  LANGUAGES CXX)
endif()

set(CMAKE_CXX_STANDARD 17)
add_link_options("-Wl,--no-undefined")

if (NOT DEFINED ENV{CAFANA})
	message(FATAL_ERROR "$CAFANA is not defined.  You won't be able to build these CAFAna analysis files without it!")
endif()

#------------------------------------------------------------------------

list(APPEND CMAKE_MODULE_PATH "$ENV{CAFANA}/cmake")
include($ENV{CAFANA}/cmake/cmessage.cmake)
include($ENV{CAFANA}/cmake/FindExternals.cmake)

find_package(CAFAna REQUIRED)
if (NOT CAFAna_FOUND)
	message(FATAL_ERROR "Could not find CAFAna!")
endif()

find_package(DUNEPlotStyle)
if(DUNEPlotStyle_FOUND)
	add_compile_options(-DLBL2025_USE_DUNESTYLE)
endif()

set(LBL_CAFANA_USE_STAN True)
if ("$ENV{CAFANA_USE_STAN}" STREQUAL "0")
	message(WARNING "CAFAna was built with Stan support disabled.  Propagating that to LBL...")
	set(LBL_CAFANA_USE_STAN False)
elseif (DEFINED ENV{CAFANA_USE_STAN})
	message(WARNING "\$CAFANA_USE_STAN has value '$ENV{CAFANA_USE_STAN}', which I interpret to mean I *should* depend on Stan.  Here goes...")
endif()

set(LBL_CAFANA_INCDIRS
	# CAFAna itself
	$ENV{CAFANA}/include

	# CAFAna's dependencies
	$ENV{ROOT_INC}
	$ENV{BOOST_INC}
	$ENV{EIGEN_INC}
	$ENV{OSCLIB_INC}
	$ENV{SRPROXY_INC}
	$ENV{CAFANACORE_INC}
	$ENV{DUNEANAOBJ_INC}

	${CMAKE_CURRENT_SOURCE_DIR}
)
if(LBL_CAFANA_USE_STAN)
	set(LBL_CAFANA_INCDIRS ${LBL_CAFANA_INCDIRS}
		$ENV{SUNDIALS_INC}
		$ENV{STAN_MATH_INC}
		$ENV{STAN_INC}
		$ENV{TBB_INC}
	)
endif()


# otherwise we will get errors about TBB
add_compile_options(-DTBB_INTERFACE_NEW)
set( CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -Wl,--no-as-needed" )

if(NOT LBL_CAFANA_USE_STAN)
	remove_definitions(-DCAFANA_USE_STAN)
endif()

# import duneanasel

include(FetchContent)

SET(duneanasel_USE_SRProxy ON)

# Using a local clone (/LBL/duneanasel, i.e. a sibling of lblpwgtools on the
# host) instead of fetching fresh from GitHub, so local edits (e.g. adding a
# 2x2 ND-LAr geometry namespace) can be made and built against directly.
FetchContent_Declare(
		duneanasel
		SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../duneanasel
)

SET(duneanasel_USE_UPS_duneanaobj ON)   # CAFAna will have set up UPS packages for stuff
FetchContent_MakeAvailable(duneanasel)

# duneanasel's CMakeLists.txt only ever sets the CMake option
# 'duneanasel_USE_SRProxy'; it never propagates that choice to consumers as
# the preprocessor macro 'duneanasel_USE_SRPROXY' that
# duneanasel/common/type_traits.h actually checks. Without this define, the
# macro is implicitly 0 and Proxyable<...> static_asserts out for any
# caf::Proxy<T> argument, even though SRProxy support is otherwise enabled
# and available (SRPROXY_INC). Define it explicitly for our own build.
add_compile_definitions(duneanasel_USE_SRPROXY=1)

################################################

include_directories(${LBL_CAFANA_INCDIRS})

#get_property(dirs DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY INCLUDE_DIRECTORIES)
#foreach(dir ${dirs})
#	message(STATUS " with incdir: '${dir}'")
#endforeach()

find_library(CAFANACOREEXT CAFAnaCoreExt $ENV{CAFANACORE_LIB})
find_library(STANDARDRECORD duneanaobj_StandardRecord $ENV{DUNEANAOBJ_LIB})
find_library(STANDARDRECORDPROXY duneanaobj_StandardRecordProxy $ENV{DUNEANAOBJ_LIB})

#------------------------------------------------------------------------

# this is extremely lazy, but probably doesn't hurt anything.
# just link *all* the libraries (including CAFAna dependencies and all the CAFAna libraries themselves)
function(link_all_libs tgt)
	target_link_libraries(${tgt}
			${STANDARDRECORDPROXY}
			CAFAnaCore::Ext
			OscLib::All
			ROOT::ROOT
			Boost::filesystem
			CAFAna::All
			duneanasel::all
			-Wl,--no-as-needed
	)
	if(LBL_CAFANA_USE_STAN)
		target_link_libraries(${tgt} Stan::All)
	endif()
endfunction()


add_subdirectory(lbl2025)
add_subdirectory(progs)
