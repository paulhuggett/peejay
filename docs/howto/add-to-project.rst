Add peejay to your project
==========================

peejay is header-only. To use it, your compiler needs the peejay ``include``
directory and the include directory of `icubaby <https://github.com/paulhuggett/icubaby>`_,
peejay's one dependency. peejay 2.1 needs icubaby 1.5 or later. Both libraries must be
compiled as C++20 or later.

With CMake ``FetchContent``
---------------------------

This is the easiest way. CMake downloads peejay and icubaby when the project is
configured:

.. code-block:: cmake

   cmake_minimum_required(VERSION 3.22)
   project(my_app LANGUAGES CXX)

   include(FetchContent)
   set(PEEJAY_UNITTEST No)       # Don't build peejay's own unit tests,
   set(PEEJAY_SYSTEMTEST No)     # its system tests,
   set(PEEJAY_DOC_EXAMPLES No)   # or its documentation examples.
   FetchContent_Declare(
     peejay
     GIT_REPOSITORY https://github.com/paulhuggett/peejay.git
     GIT_TAG v2.1   # A release tag. A commit hash pins the source exactly.
   )
   FetchContent_MakeAvailable(peejay)

   add_executable(my_app main.cpp)
   target_compile_features(my_app PRIVATE cxx_std_20)
   target_link_libraries(my_app PRIVATE peejay::peejay)

The ``peejay::peejay`` target carries the include paths for both libraries.

Setting ``PEEJAY_UNITTEST``, ``PEEJAY_SYSTEMTEST``, and ``PEEJAY_DOC_EXAMPLES`` to
``No`` before ``FetchContent_MakeAvailable()`` stops peejay from downloading the required
dependencies and building its tests and examples as part of your project. Releases up to
v2.5 need these settings. In later releases ``No`` is already the default when peejay is
part of another project.
:ref:`howto/add-to-project:cmake options` lists the other settings.

With a Git submodule
--------------------

If you keep your dependencies in your own repository, add peejay as a submodule and
include it with ``add_subdirectory()``:

.. code-block:: console

   $ git submodule add https://github.com/paulhuggett/peejay.git third_party/peejay
   $ git -C third_party/peejay checkout v2.1

.. code-block:: cmake

   set(PEEJAY_UNITTEST No)       # Don't build peejay's own unit tests,
   set(PEEJAY_SYSTEMTEST No)     # its system tests,
   set(PEEJAY_DOC_EXAMPLES No)   # or its documentation examples.
   add_subdirectory(third_party/peejay)
   target_link_libraries(my_app PRIVATE peejay::peejay)

peejay's own ``CMakeLists.txt`` still fetches icubaby with ``FetchContent``. To use a
copy of icubaby that you already have, set ``FETCHCONTENT_SOURCE_DIR_ICUBABY`` to its
directory when you configure. It must be icubaby 1.5 or later.

As an installed package
-----------------------

You can install peejay once and use it from any number of projects. From a clone
of the peejay repository, build the library and install it, along with icubaby:

.. code-block:: console

   $ cmake -S . -B build -D CMAKE_BUILD_TYPE=Release -D PEEJAY_UNITTEST=No -D PEEJAY_SYSTEMTEST=No \
       -D PEEJAY_DOC_EXAMPLES=No
   $ cmake --build build --target peejay
   $ cmake --install build --prefix /opt/peejay

Your project then finds it with ``find_package()``:

.. code-block:: cmake

   find_package(peejay 2.1 REQUIRED)
   target_link_libraries(my_app PRIVATE peejay::peejay)

If the install prefix is not one that CMake searches by default, tell CMake where
it is when you configure your project, for example with
``-D CMAKE_PREFIX_PATH=/opt/peejay``.

The package accepts a request for any 2.x version up to the one installed. Linking
to ``peejay::peejay`` also brings in icubaby's installed headers.

CMake options
-------------

peejay's ``CMakeLists.txt`` has these options. Set them with ``-D`` when you configure
peejay's own build, as in ``cmake -S . -B build -D PEEJAY_UNITTEST=No``, or with
``set()`` before ``FetchContent_MakeAvailable()`` or ``add_subdirectory()``.

.. list-table::
   :header-rows: 1
   :widths: 30 12 58

   * - Option
     - Default
     - Effect
   * - ``PEEJAY_UNITTEST``
     - ``Yes`` [#top-level]_
     - Builds the unit tests, and downloads Google Test to do so. Also enables
       ``ctest``, which runs the unit tests and the documentation's example programs.
       Set it to ``No`` when you only want the library: then neither peejay's nor
       icubaby's unit tests are built.
   * - ``PEEJAY_SYSTEMTEST``
     - ``Yes`` [#top-level]_
     - Downloads `JSONTestSuite <https://github.com/nst/JSONTestSuite>`_ and adds the
       ``pj2-check`` target, which runs peejay over its parsing tests. The target needs
       Python 3, and the build directory must be inside peejay's source tree. Set it to
       ``No`` when you only want the library.
   * - ``PEEJAY_DOC_EXAMPLES``
     - ``Yes`` [#top-level]_
     - Builds the example programs that the documentation includes, and compiles them a
       second time with exceptions disabled to check that peejay supports this. When
       ``PEEJAY_UNITTEST`` is also on, ``ctest`` runs each of them, to check that the
       documentation stays correct. Set it to ``No`` when you only want the library.
   * - ``PEEJAY_FUZZTEST``
     - ``No``
     - Builds the fuzz tests, and downloads `FuzzTest <https://github.com/google/fuzztest>`_
       to do so. Requires ``PEEJAY_UNITTEST``.
   * - ``PEEJAY_WERROR``
     - ``No``
     - Treats compiler warnings as errors in peejay's own targets.
   * - ``PEEJAY_SANITIZE``
     - ``No``
     - Builds peejay's own targets with AddressSanitizer and UndefinedBehaviorSanitizer.
       GCC and Clang only.
   * - ``PEEJAY_COVERAGE``
     - ``No``
     - Builds peejay's own targets with code coverage instrumentation. GCC and Clang
       only.
   * - ``PEEJAY_MPROTECT_VARIANT``
     - ``No``
     - Defines ``PEEJAY_MPROTECT_VARIANT=1`` for ``peejay::peejay`` and everything that
       links to it. In builds without ``NDEBUG`` on Linux, macOS, and Windows, the
       parser's internal state is then kept in memory pages that are protected while
       they are unused, so a stray access crashes at once. It is a debugging aid and
       makes the parser slower.
   * - ``PEEJAY_MINIMAL_ERROR_MESSAGES``
     - ``No``
     - Defines ``PEEJAY_MINIMAL_ERROR_MESSAGES=1`` for ``peejay::peejay`` and everything
       that links to it. The ``message()`` of each peejay error is then just the error's
       number, such as ``"12"``, and the description strings are left out of your program.
       See :ref:`reference/errors:minimal error messages`.
   * - ``PEEJAY_KLEE_DUMMY``
     - ``No``
     - Compiles the `KLEE <https://klee-se.org>`_ test sources against a stand-in for
       KLEE's header, to check that they build. When KLEE itself is found, the real KLEE
       targets are built instead, and this option has no effect.

.. [#top-level] The default is ``Yes`` when you build peejay itself, and ``No`` when peejay is part of
   another project through ``FetchContent`` or ``add_subdirectory()``. Releases up to v2.5 always default
   to ``Yes``.

Only ``PEEJAY_MPROTECT_VARIANT`` and ``PEEJAY_MINIMAL_ERROR_MESSAGES`` change how your own code is compiled. The others
affect only peejay's own targets.

Without CMake
-------------

Add both include directories to your compiler's search path and select C++20:

.. code-block:: console

   $ c++ -std=c++20 -I peejay/include -I icubaby/include main.cpp -o my_app

Which header to include
-----------------------

Include only the header that provides what you use. Each one includes the parser.

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Header
     - Provides
   * - ``peejay/json.hpp``
     - :cpp:class:`peejay::parser`, the concepts, the policies, and the error codes.
       Include this when you write your own backend.
   * - ``peejay/null.hpp``
     - The :cpp:class:`peejay::null` backend, for validation.
   * - ``peejay/dom.hpp``
     - The :cpp:class:`peejay::dom::dom` backend and :cpp:class:`peejay::dom::element`.
   * - ``peejay/writer.hpp``
     - The :cpp:class:`peejay::writer` backend, which writes JSON text.
   * - ``peejay/rules/non_terminal_rule.hpp``
     - All of the :doc:`rules <../reference/rules>`: the context, the rule base class, the
       terminal rules, ``object_rule``, ``lenient_object_rule``, ``homogeneous_array_rule``,
       ``enum_rule``, and ``skip_rule``.
   * - ``peejay/rules/terminals.hpp``
     - The context, the rule base class, and the terminal rules only. Include this
       when your own rules don't use the others.
