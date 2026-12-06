Ignore properties that you don't need
=====================================

An :cpp:class:`peejay::rules::object_rule` rejects any key that is not one of its
properties. That is a good check when you control the documents, but many documents carry
more than you need: a configuration file with settings for other tools, or a response
from a web service that adds properties over time. A
:cpp:class:`peejay::rules::lenient_object_rule` reads the properties that you list and
skips any others, along with their values.

This program reads a package's name, version, author, and whether it is private from a
manifest that may contain anything else:

.. literalinclude:: ../examples/howto_rules_lenient.cpp
   :language: cpp
   :start-after: SPDX-License-Identifier: MIT

Output:

.. code-block:: text

   widget 1.4.0 by Ada private=false
   gadget 0.1.0 by (unknown) private=true
   incomplete object
   unexpected number

``lenient_object_rule`` takes the same template arguments and constructors as
``object_rule``, so changing from one to the other means changing only the base class.
:doc:`read-optional-properties` explains the two lists of properties.

How it works
------------

When the rule finds a key that is neither required nor optional, it pushes a
:cpp:class:`peejay::rules::skip_rule`, which accepts the key's value and discards it. A
value that is an array or object is skipped with everything inside it, so the
``dependencies`` object in the first document is skipped as a whole, including the
``sprocket`` object within it.

``skip_rule`` counts how deeply it is nested rather than pushing more rules, so it needs
only one place on the stack. A lenient rule needs no more stack space than an
``object_rule`` with the same properties.

Some points to notice
---------------------

* Leniency applies to one object at a time. ``person_rule`` is lenient too, so the
  ``email`` property inside ``author`` is skipped. If ``person_rule`` were an
  ``object_rule``, the first document would fail with ``unrecognized property``.
* Required properties are still required. The third document lacks ``version``, so it
  fails with ``incomplete object`` when the object ends, although it has another key.
* A property that the rule knows must still have the right type. The fourth document's
  ``version`` is a number rather than a string, so it fails with ``unexpected number``.
* Skipped values are still checked. They must be valid JSON, and they count towards the
  policy's ``max_stack_depth`` like any other value.

Doing something with the other keys
-----------------------------------

To act on the keys that the rule doesn't recognize, override ``unknown_key()``. It is
passed each such key, and it must push a rule for the key's value or return an error. For
example, to count the other keys but still skip their values:

.. code-block:: cpp

   std::error_code unknown_key(context_base<policies>* const context, std::u8string_view const) override {
     ++extra_keys_;
     return this->push<skip_rule<policies>>(this, context);
   }

To accept only some other keys, return the result of ``lenient_object_rule``'s
``unknown_key()`` for the keys to skip, and ``error::unrecognized_property`` for the
rest. :doc:`../reference/rules` describes ``unknown_key()`` in full.
