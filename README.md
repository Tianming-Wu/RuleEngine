<h1 align="center">RuleEngine</h1>

RuleEngine is a framework that provides a simple and efficient way to create and manage rules in C++.
It also provides a simple and efficient way to serialize and deserialize rules, which can be used to save and load rules from files or other storage mediums. It is even possible to send rules over the network.

It provides a plain rule engine that has multiple entries under the same level, matched in order and execute the task defined by the first matched entry.

For the usage example, check `Example.cpp`, which provides a simple rule engine that matches the input string with the predefined rules and executes the corresponding tasks.

Or, for a more complex example that shows how complex the system can be, check `ComplexExample.cpp` which provides a powerful rule engine for process startup request matching, which is used in my AutoSudo project.




# License
This is free software under the MIT License. See LICENSE for details.