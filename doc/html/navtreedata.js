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
      [ "Parallel Streams", "md_doc_2_benchmark.html#autotoc_md5", null ],
      [ "Running the Benchmarks", "md_doc_2_benchmark.html#autotoc_md6", null ]
    ] ],
    [ "Comparison With Loops and C++ Ranges", "md_doc_2_comparison.html", [
      [ "In Short", "md_doc_2_comparison.html#autotoc_md8", null ],
      [ "Benchmarks", "md_doc_2_comparison.html#autotoc_md9", [
        [ "1 Million Elements, in Milliseconds", "md_doc_2_comparison.html#autotoc_md10", null ],
        [ "10 Elements, in Nanoseconds", "md_doc_2_comparison.html#autotoc_md11", null ],
        [ "On Linux With GCC", "md_doc_2_comparison.html#autotoc_md12", null ]
      ] ],
      [ "Correctness", "md_doc_2_comparison.html#autotoc_md13", [
        [ "Pitfalls of Each Style", "md_doc_2_comparison.html#autotoc_md14", null ],
        [ "Fixed Issues", "md_doc_2_comparison.html#autotoc_md15", null ]
      ] ],
      [ "Pros and Cons", "md_doc_2_comparison.html#autotoc_md16", null ],
      [ "Running the Comparison", "md_doc_2_comparison.html#autotoc_md17", null ]
    ] ],
    [ "User Guide", "md_doc_2_user_guide.html", [
      [ "Introduction", "md_doc_2_user_guide.html#autotoc_md19", null ],
      [ "Transformations", "md_doc_2_user_guide.html#autotoc_md20", [
        [ "Map", "md_doc_2_user_guide.html#autotoc_md21", null ],
        [ "Flatten", "md_doc_2_user_guide.html#autotoc_md22", null ],
        [ "Filter", "md_doc_2_user_guide.html#autotoc_md23", null ],
        [ "Skip", "md_doc_2_user_guide.html#autotoc_md24", null ],
        [ "Limit", "md_doc_2_user_guide.html#autotoc_md25", null ],
        [ "Distinct", "md_doc_2_user_guide.html#autotoc_md26", null ],
        [ "Sorted", "md_doc_2_user_guide.html#autotoc_md27", null ],
        [ "Reverse", "md_doc_2_user_guide.html#autotoc_md28", null ],
        [ "Sliding Window", "md_doc_2_user_guide.html#autotoc_md29", null ],
        [ "Fixed Window", "md_doc_2_user_guide.html#autotoc_md30", null ]
      ] ],
      [ "Reductions", "md_doc_2_user_guide.html#autotoc_md31", [
        [ "Reduce", "md_doc_2_user_guide.html#autotoc_md32", null ],
        [ "For Each", "md_doc_2_user_guide.html#autotoc_md33", null ],
        [ "Match", "md_doc_2_user_guide.html#autotoc_md34", null ],
        [ "Head, Tail and Find", "md_doc_2_user_guide.html#autotoc_md35", null ]
      ] ],
      [ "Parallel Streams", "md_doc_2_user_guide.html#autotoc_md36", null ],
      [ "Collectors", "md_doc_2_user_guide.html#autotoc_md37", [
        [ "Group by", "md_doc_2_user_guide.html#autotoc_md38", [
          [ "Group by on Single Column", "md_doc_2_user_guide.html#autotoc_md39", null ],
          [ "Group by on Single Column with modified key type", "md_doc_2_user_guide.html#autotoc_md40", null ],
          [ "Group by on Single Column with modified value type", "md_doc_2_user_guide.html#autotoc_md41", null ],
          [ "Cascading Group by", "md_doc_2_user_guide.html#autotoc_md42", null ],
          [ "Aggregate results", "md_doc_2_user_guide.html#autotoc_md43", null ]
        ] ],
        [ "Collect as containers", "md_doc_2_user_guide.html#autotoc_md44", [
          [ "Collect as vector", "md_doc_2_user_guide.html#autotoc_md45", null ],
          [ "Collect as set", "md_doc_2_user_guide.html#autotoc_md46", null ],
          [ "Collect as any container", "md_doc_2_user_guide.html#autotoc_md47", null ],
          [ "Collect as map", "md_doc_2_user_guide.html#autotoc_md48", null ]
        ] ],
        [ "Counting and Then", "md_doc_2_user_guide.html#autotoc_md49", null ],
        [ "Joining string", "md_doc_2_user_guide.html#autotoc_md50", null ],
        [ "Partitioning by", "md_doc_2_user_guide.html#autotoc_md51", null ],
        [ "Averaging", "md_doc_2_user_guide.html#autotoc_md52", null ],
        [ "Counting", "md_doc_2_user_guide.html#autotoc_md53", null ],
        [ "Summing", "md_doc_2_user_guide.html#autotoc_md54", null ]
      ] ]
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
"streamablevector_8h.html",
"structaalbatross_1_1utils_1_1streams_1_1_flat_map_processor.html"
];

var SYNCONMSG = 'click to disable panel synchronisation';
var SYNCOFFMSG = 'click to enable panel synchronisation';