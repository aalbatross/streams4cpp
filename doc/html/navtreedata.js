/*
 @licstart  The following is the entire license notice for the JavaScript code in this file.

 The MIT License (MIT)

 Copyright (C) 1997-2020 by Dimitri van Heesch

 Permission is hereby granted, free of charge, to any person obtaining a copy of this software
 and associated documentation files (the "Software"), to deal in the Software without restriction,
 including without limitation the rights to use, copy, modify, merge, publish, distribute,
 sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all copies or
 substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING
 BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
 DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

 @licend  The above is the entire license notice for the JavaScript code in this file
*/
var NAVTREE =
[
  [ "streams4cpp", "index.html", [
    [ "Benchmarks", "md_doc_2_benchmark.html", [
      [ "Introduction", "index.html#autotoc_md96", null ],
      [ "Features", "index.html#autotoc_md97", null ],
      [ "Quick Start", "index.html#autotoc_md98", null ],
      [ "Documentation", "index.html#autotoc_md99", null ],
      [ "Illustrative Examples", "index.html#autotoc_md100", [
        [ "Word Count in a File", "index.html#autotoc_md101", null ],
        [ "Moving average on stream", "index.html#autotoc_md102", null ],
        [ "Using several threads", "index.html#autotoc_md103", null ],
        [ "Reading CSV file line by line to POD(Plain Old data)", "index.html#autotoc_md104", null ]
      ] ],
      [ "Installation Guide", "index.html#autotoc_md105", [
        [ "Install It", "index.html#autotoc_md106", null ],
        [ "Build the Tests and Benchmarks", "index.html#autotoc_md107", null ]
      ] ],
      [ "Environment", "md_doc_2_benchmark.html#autotoc_md1", null ],
      [ "Collectors Benchmark Results", "md_doc_2_benchmark.html#autotoc_md2", null ],
      [ "Results on Linux With GCC", "md_doc_2_benchmark.html#autotoc_md3", null ],
      [ "Operations of Stream and UBStream", "md_doc_2_benchmark.html#autotoc_md4", null ],
      [ "Parallel Streams", "md_doc_2_benchmark.html#autotoc_md5", null ],
      [ "Running the Benchmarks", "md_doc_2_benchmark.html#autotoc_md6", null ]
    ] ],
    [ "Comparison With Loops and C++ Ranges", "md_doc_2_comparison.html", [
      [ "In Short", "md_doc_2_comparison.html#autotoc_md10", null ],
      [ "Benchmarks", "md_doc_2_comparison.html#autotoc_md11", [
        [ "Sequential", "md_doc_2_comparison.html#autotoc_md8", null ],
        [ "Parallel", "md_doc_2_comparison.html#autotoc_md9", null ],
        [ "1 Million Elements, in Milliseconds", "md_doc_2_comparison.html#autotoc_md12", null ],
        [ "1 Million Elements in Order, in Milliseconds", "md_doc_2_comparison.html#autotoc_md13", null ],
        [ "Limiting, Combining and Grouping 1 Million Elements, in Milliseconds", "md_doc_2_comparison.html#autotoc_md14", null ],
        [ "10 Elements, in Nanoseconds", "md_doc_2_comparison.html#autotoc_md15", null ],
        [ "On Linux With GCC", "md_doc_2_comparison.html#autotoc_md16", null ],
        [ "Sequential and Parallel", "md_doc_2_comparison.html#autotoc_md17", null ]
      ] ],
      [ "What Ranges Offer", "md_doc_2_comparison.html#autotoc_md18", null ],
      [ "Correctness", "md_doc_2_comparison.html#autotoc_md19", [
        [ "Pitfalls of Each Style", "md_doc_2_comparison.html#autotoc_md20", null ],
        [ "Several Threads", "md_doc_2_comparison.html#autotoc_md21", null ]
      ] ],
      [ "Pros and Cons", "md_doc_2_comparison.html#autotoc_md22", null ],
      [ "Running the Comparison", "md_doc_2_comparison.html#autotoc_md23", null ]
    ] ],
    [ "User Guide", "md_doc_2_user_guide.html", [
      [ "Introduction", "md_doc_2_user_guide.html#autotoc_md25", [
        [ "Setup", "md_doc_2_user_guide.html#autotoc_md26", null ],
        [ "Stream or UBStream", "md_doc_2_user_guide.html#autotoc_md27", null ]
      ] ],
      [ "Creating Streams", "md_doc_2_user_guide.html#autotoc_md28", [
        [ "From iterators", "md_doc_2_user_guide.html#autotoc_md29", null ],
        [ "From streamable collections", "md_doc_2_user_guide.html#autotoc_md30", null ],
        [ "Using a stream several times", "md_doc_2_user_guide.html#autotoc_md31", null ],
        [ "Storing a chain", "md_doc_2_user_guide.html#autotoc_md32", null ],
        [ "Keeping a copy with view", "md_doc_2_user_guide.html#autotoc_md33", null ],
        [ "From a file", "md_doc_2_user_guide.html#autotoc_md34", null ],
        [ "From a range or a function", "md_doc_2_user_guide.html#autotoc_md35", null ],
        [ "From your own source", "md_doc_2_user_guide.html#autotoc_md36", null ]
      ] ],
      [ "Transformations", "md_doc_2_user_guide.html#autotoc_md37", [
        [ "Map", "md_doc_2_user_guide.html#autotoc_md38", null ],
        [ "Filter", "md_doc_2_user_guide.html#autotoc_md39", null ],
        [ "Skip", "md_doc_2_user_guide.html#autotoc_md40", null ],
        [ "Limit", "md_doc_2_user_guide.html#autotoc_md41", null ],
        [ "Take While, Take Until and Skip While", "md_doc_2_user_guide.html#autotoc_md42", null ],
        [ "Scan", "md_doc_2_user_guide.html#autotoc_md43", null ],
        [ "Distinct Until Changed", "md_doc_2_user_guide.html#autotoc_md44", null ],
        [ "Peek", "md_doc_2_user_guide.html#autotoc_md45", null ],
        [ "Concat With and Start With", "md_doc_2_user_guide.html#autotoc_md46", null ],
        [ "Zip With", "md_doc_2_user_guide.html#autotoc_md47", null ],
        [ "Index", "md_doc_2_user_guide.html#autotoc_md48", null ],
        [ "Default If Empty", "md_doc_2_user_guide.html#autotoc_md49", null ],
        [ "Repeat", "md_doc_2_user_guide.html#autotoc_md50", null ],
        [ "Distinct", "md_doc_2_user_guide.html#autotoc_md51", null ],
        [ "Sorted", "md_doc_2_user_guide.html#autotoc_md52", null ],
        [ "Reverse", "md_doc_2_user_guide.html#autotoc_md53", null ],
        [ "Flatten", "md_doc_2_user_guide.html#autotoc_md54", null ],
        [ "Sliding Window", "md_doc_2_user_guide.html#autotoc_md55", null ],
        [ "Fixed Window", "md_doc_2_user_guide.html#autotoc_md56", null ],
        [ "Buffer", "md_doc_2_user_guide.html#autotoc_md57", null ],
        [ "Buffer Until and Buffer While", "md_doc_2_user_guide.html#autotoc_md58", null ]
      ] ],
      [ "Reductions", "md_doc_2_user_guide.html#autotoc_md59", [
        [ "Reduce", "md_doc_2_user_guide.html#autotoc_md60", null ],
        [ "Sum and Count", "md_doc_2_user_guide.html#autotoc_md61", null ],
        [ "Min and Max", "md_doc_2_user_guide.html#autotoc_md62", null ],
        [ "Match", "md_doc_2_user_guide.html#autotoc_md63", null ],
        [ "Head, Tail and Find", "md_doc_2_user_guide.html#autotoc_md64", null ],
        [ "For Each", "md_doc_2_user_guide.html#autotoc_md65", null ],
        [ "Containers", "md_doc_2_user_guide.html#autotoc_md66", null ],
        [ "Grouped By", "md_doc_2_user_guide.html#autotoc_md67", null ]
      ] ],
      [ "Parallel Streams", "md_doc_2_user_guide.html#autotoc_md68", [
        [ "When to use it", "md_doc_2_user_guide.html#autotoc_md69", null ],
        [ "What runs in parallel", "md_doc_2_user_guide.html#autotoc_md70", null ],
        [ "Writing safe functions", "md_doc_2_user_guide.html#autotoc_md71", null ],
        [ "Exceptions", "md_doc_2_user_guide.html#autotoc_md72", null ],
        [ "Using your own thread pool", "md_doc_2_user_guide.html#autotoc_md73", null ],
        [ "Linking", "md_doc_2_user_guide.html#autotoc_md74", null ]
      ] ],
      [ "Tips for Speed", "md_doc_2_user_guide.html#autotoc_md75", null ],
      [ "Collectors", "md_doc_2_user_guide.html#autotoc_md76", [
        [ "Group by", "md_doc_2_user_guide.html#autotoc_md77", [
          [ "Group by on Single Column", "md_doc_2_user_guide.html#autotoc_md78", null ],
          [ "Group by on Several Columns", "md_doc_2_user_guide.html#autotoc_md79", null ],
          [ "Process the groups", "md_doc_2_user_guide.html#autotoc_md80", null ],
          [ "Cascading Group by", "md_doc_2_user_guide.html#autotoc_md81", null ]
        ] ],
        [ "Partitioning by", "md_doc_2_user_guide.html#autotoc_md82", null ],
        [ "Mapping", "md_doc_2_user_guide.html#autotoc_md83", null ],
        [ "Collecting and Then", "md_doc_2_user_guide.html#autotoc_md84", null ],
        [ "Joining string", "md_doc_2_user_guide.html#autotoc_md85", null ],
        [ "Counting", "md_doc_2_user_guide.html#autotoc_md86", null ],
        [ "Summing", "md_doc_2_user_guide.html#autotoc_md87", null ],
        [ "Averaging", "md_doc_2_user_guide.html#autotoc_md88", null ],
        [ "Smallest and largest", "md_doc_2_user_guide.html#autotoc_md89", null ],
        [ "Reducing", "md_doc_2_user_guide.html#autotoc_md90", null ],
        [ "Collect as containers", "md_doc_2_user_guide.html#autotoc_md91", [
          [ "Collect as any container", "md_doc_2_user_guide.html#autotoc_md92", null ],
          [ "Collect as map", "md_doc_2_user_guide.html#autotoc_md93", null ]
        ] ],
        [ "Write your own Collector", "md_doc_2_user_guide.html#autotoc_md94", null ]
      ] ],
      [ "Common Mistakes", "md_doc_2_user_guide.html#autotoc_md95", null ]
    ] ],
    [ "Namespaces", "namespaces.html", [
      [ "Namespace List", "namespaces.html", "namespaces_dup" ],
      [ "Namespace Members", "namespacemembers.html", [
        [ "All", "namespacemembers.html", null ],
        [ "Functions", "namespacemembers_func.html", null ]
      ] ]
    ] ],
    [ "Classes", "annotated.html", [
      [ "Class List", "annotated.html", "annotated_dup" ],
      [ "Class Index", "classes.html", null ],
      [ "Class Hierarchy", "hierarchy.html", "hierarchy" ],
      [ "Class Members", "functions.html", [
        [ "All", "functions.html", "functions_dup" ],
        [ "Functions", "functions_func.html", "functions_func" ],
        [ "Variables", "functions_vars.html", null ],
        [ "Typedefs", "functions_type.html", null ],
        [ "Related Symbols", "functions_rela.html", null ]
      ] ]
    ] ],
    [ "Files", "files.html", [
      [ "File List", "files.html", "files_dup" ]
    ] ]
  ] ]
];

var NAVTREEINDEX =
[
"annotated.html",
"md_doc_2_user_guide.html#autotoc_md85",
"structaalbatross_1_1utils_1_1iterators_1_1_list_iterator.html#a1fb6ce51fcf75d9b36630d2d8071fe54",
"structaalbatross_1_1utils_1_1streams_1_1_stream.html#abea0b1d5b6256e70b89dcc7264e9e5be"
];

var SYNCONMSG = 'click to disable panel synchronisation';
var SYNCOFFMSG = 'click to enable panel synchronisation';