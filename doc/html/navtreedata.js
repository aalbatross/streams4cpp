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
    [ "Introduction", "index.html", "index" ],
    [ "Benchmarks", "md_doc_2_benchmark.html", [
      [ "Environment", "md_doc_2_benchmark.html#autotoc_md1", null ],
      [ "Collectors Benchmark Results", "md_doc_2_benchmark.html#autotoc_md2", null ],
      [ "Improvement Over the Previous Implementation", "md_doc_2_benchmark.html#autotoc_md3", null ],
      [ "Results on Linux With GCC", "md_doc_2_benchmark.html#autotoc_md4", null ],
      [ "Operations of Stream and UBStream", "md_doc_2_benchmark.html#autotoc_md5", null ],
      [ "Parallel Streams", "md_doc_2_benchmark.html#autotoc_md6", null ],
      [ "Running the Benchmarks", "md_doc_2_benchmark.html#autotoc_md7", null ]
    ] ],
    [ "Comparison With Loops and C++ Ranges", "md_doc_2_comparison.html", [
      [ "In Short", "md_doc_2_comparison.html#autotoc_md9", null ],
      [ "Benchmarks", "md_doc_2_comparison.html#autotoc_md10", [
        [ "1 Million Elements, in Milliseconds", "md_doc_2_comparison.html#autotoc_md11", null ],
        [ "Limiting, Combining and Grouping 1 Million Elements, in Milliseconds", "md_doc_2_comparison.html#autotoc_md12", null ],
        [ "10 Elements, in Nanoseconds", "md_doc_2_comparison.html#autotoc_md13", null ],
        [ "On Linux With GCC", "md_doc_2_comparison.html#autotoc_md14", null ],
        [ "With Several Threads", "md_doc_2_comparison.html#autotoc_md15", null ]
      ] ],
      [ "What Ranges Offer", "md_doc_2_comparison.html#autotoc_md16", null ],
      [ "Correctness", "md_doc_2_comparison.html#autotoc_md17", [
        [ "Pitfalls of Each Style", "md_doc_2_comparison.html#autotoc_md18", null ],
        [ "Several Threads", "md_doc_2_comparison.html#autotoc_md19", null ],
        [ "Fixed Issues", "md_doc_2_comparison.html#autotoc_md20", null ]
      ] ],
      [ "Pros and Cons", "md_doc_2_comparison.html#autotoc_md21", null ],
      [ "Running the Comparison", "md_doc_2_comparison.html#autotoc_md22", null ]
    ] ],
    [ "User Guide", "md_doc_2_user_guide.html", [
      [ "Introduction", "md_doc_2_user_guide.html#autotoc_md24", [
        [ "Setup", "md_doc_2_user_guide.html#autotoc_md25", null ],
        [ "Stream or UBStream", "md_doc_2_user_guide.html#autotoc_md26", null ]
      ] ],
      [ "Creating Streams", "md_doc_2_user_guide.html#autotoc_md27", [
        [ "From iterators", "md_doc_2_user_guide.html#autotoc_md28", null ],
        [ "From streamable collections", "md_doc_2_user_guide.html#autotoc_md29", null ],
        [ "Using a stream several times", "md_doc_2_user_guide.html#autotoc_md30", null ],
        [ "Storing a chain", "md_doc_2_user_guide.html#autotoc_md31", null ],
        [ "Keeping a copy with view", "md_doc_2_user_guide.html#autotoc_md32", null ],
        [ "From a file", "md_doc_2_user_guide.html#autotoc_md33", null ],
        [ "From a range or a function", "md_doc_2_user_guide.html#autotoc_md34", null ],
        [ "From your own source", "md_doc_2_user_guide.html#autotoc_md35", null ]
      ] ],
      [ "Transformations", "md_doc_2_user_guide.html#autotoc_md36", [
        [ "Map", "md_doc_2_user_guide.html#autotoc_md37", null ],
        [ "Filter", "md_doc_2_user_guide.html#autotoc_md38", null ],
        [ "Skip", "md_doc_2_user_guide.html#autotoc_md39", null ],
        [ "Limit", "md_doc_2_user_guide.html#autotoc_md40", null ],
        [ "Take While, Take Until and Skip While", "md_doc_2_user_guide.html#autotoc_md41", null ],
        [ "Scan", "md_doc_2_user_guide.html#autotoc_md42", null ],
        [ "Distinct Until Changed", "md_doc_2_user_guide.html#autotoc_md43", null ],
        [ "Peek", "md_doc_2_user_guide.html#autotoc_md44", null ],
        [ "Concat With and Start With", "md_doc_2_user_guide.html#autotoc_md45", null ],
        [ "Zip With", "md_doc_2_user_guide.html#autotoc_md46", null ],
        [ "Index", "md_doc_2_user_guide.html#autotoc_md47", null ],
        [ "Default If Empty", "md_doc_2_user_guide.html#autotoc_md48", null ],
        [ "Repeat", "md_doc_2_user_guide.html#autotoc_md49", null ],
        [ "Distinct", "md_doc_2_user_guide.html#autotoc_md50", null ],
        [ "Sorted", "md_doc_2_user_guide.html#autotoc_md51", null ],
        [ "Reverse", "md_doc_2_user_guide.html#autotoc_md52", null ],
        [ "Flatten", "md_doc_2_user_guide.html#autotoc_md53", null ],
        [ "Sliding Window", "md_doc_2_user_guide.html#autotoc_md54", null ],
        [ "Fixed Window", "md_doc_2_user_guide.html#autotoc_md55", null ],
        [ "Buffer", "md_doc_2_user_guide.html#autotoc_md56", null ],
        [ "Buffer Until and Buffer While", "md_doc_2_user_guide.html#autotoc_md57", null ]
      ] ],
      [ "Reductions", "md_doc_2_user_guide.html#autotoc_md58", [
        [ "Reduce", "md_doc_2_user_guide.html#autotoc_md59", null ],
        [ "Sum and Count", "md_doc_2_user_guide.html#autotoc_md60", null ],
        [ "Min and Max", "md_doc_2_user_guide.html#autotoc_md61", null ],
        [ "Match", "md_doc_2_user_guide.html#autotoc_md62", null ],
        [ "Head, Tail and Find", "md_doc_2_user_guide.html#autotoc_md63", null ],
        [ "For Each", "md_doc_2_user_guide.html#autotoc_md64", null ],
        [ "Containers", "md_doc_2_user_guide.html#autotoc_md65", null ],
        [ "Grouped By", "md_doc_2_user_guide.html#autotoc_md66", null ]
      ] ],
      [ "Parallel Streams", "md_doc_2_user_guide.html#autotoc_md67", [
        [ "When to use it", "md_doc_2_user_guide.html#autotoc_md68", null ],
        [ "What runs in parallel", "md_doc_2_user_guide.html#autotoc_md69", null ],
        [ "Writing safe functions", "md_doc_2_user_guide.html#autotoc_md70", null ],
        [ "Exceptions", "md_doc_2_user_guide.html#autotoc_md71", null ],
        [ "Using your own thread pool", "md_doc_2_user_guide.html#autotoc_md72", null ],
        [ "Linking", "md_doc_2_user_guide.html#autotoc_md73", null ]
      ] ],
      [ "Collectors", "md_doc_2_user_guide.html#autotoc_md74", [
        [ "Group by", "md_doc_2_user_guide.html#autotoc_md75", [
          [ "Group by on Single Column", "md_doc_2_user_guide.html#autotoc_md76", null ],
          [ "Group by on Several Columns", "md_doc_2_user_guide.html#autotoc_md77", null ],
          [ "Process the groups", "md_doc_2_user_guide.html#autotoc_md78", null ],
          [ "Cascading Group by", "md_doc_2_user_guide.html#autotoc_md79", null ]
        ] ],
        [ "Partitioning by", "md_doc_2_user_guide.html#autotoc_md80", null ],
        [ "Mapping", "md_doc_2_user_guide.html#autotoc_md81", null ],
        [ "Collecting and Then", "md_doc_2_user_guide.html#autotoc_md82", null ],
        [ "Joining string", "md_doc_2_user_guide.html#autotoc_md83", null ],
        [ "Counting", "md_doc_2_user_guide.html#autotoc_md84", null ],
        [ "Summing", "md_doc_2_user_guide.html#autotoc_md85", null ],
        [ "Averaging", "md_doc_2_user_guide.html#autotoc_md86", null ],
        [ "Smallest and largest", "md_doc_2_user_guide.html#autotoc_md87", null ],
        [ "Reducing", "md_doc_2_user_guide.html#autotoc_md88", null ],
        [ "Collect as containers", "md_doc_2_user_guide.html#autotoc_md89", [
          [ "Collect as any container", "md_doc_2_user_guide.html#autotoc_md90", null ],
          [ "Collect as map", "md_doc_2_user_guide.html#autotoc_md91", null ]
        ] ],
        [ "Write your own Collector", "md_doc_2_user_guide.html#autotoc_md92", null ]
      ] ],
      [ "Common Mistakes", "md_doc_2_user_guide.html#autotoc_md93", null ]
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
"md_doc_2_user_guide.html#autotoc_md86",
"structaalbatross_1_1utils_1_1iterators_1_1_list_iterator.html#a4bc160a011c0cf0b868527e16b647535",
"structaalbatross_1_1utils_1_1streams_1_1_stream.html#ad5ba8e38d7e64ada1ed999447cc5887f"
];

var SYNCONMSG = 'click to disable panel synchronisation';
var SYNCOFFMSG = 'click to enable panel synchronisation';