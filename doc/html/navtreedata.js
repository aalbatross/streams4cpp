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
    [ "Changelog", "md__c_h_a_n_g_e_l_o_g.html", [
      [ "Introduction", "index.html#autotoc_md104", null ],
      [ "Features", "index.html#autotoc_md105", null ],
      [ "Quick Start", "index.html#autotoc_md106", null ],
      [ "Documentation", "index.html#autotoc_md107", null ],
      [ "Illustrative Examples", "index.html#autotoc_md108", [
        [ "Word Count in a File", "index.html#autotoc_md109", null ],
        [ "Moving average on stream", "index.html#autotoc_md110", null ],
        [ "Using several threads", "index.html#autotoc_md111", null ],
        [ "Reading CSV file line by line to POD(Plain Old data)", "index.html#autotoc_md112", null ]
      ] ],
      [ "Installation Guide", "index.html#autotoc_md113", [
        [ "Install It", "index.html#autotoc_md114", null ],
        [ "Build the Tests and Benchmarks", "index.html#autotoc_md115", null ]
      ] ],
      [ "0.2.5 - 2027-01-01", "md__c_h_a_n_g_e_l_o_g.html#autotoc_md1", null ],
      [ "0.2.4 - 2026-12-31", "md__c_h_a_n_g_e_l_o_g.html#autotoc_md2", null ],
      [ "0.2.3 - 2026-12-31", "md__c_h_a_n_g_e_l_o_g.html#autotoc_md3", null ],
      [ "0.2.2 - 2026-12-30", "md__c_h_a_n_g_e_l_o_g.html#autotoc_md4", null ],
      [ "0.2.1 - 2026-12-30", "md__c_h_a_n_g_e_l_o_g.html#autotoc_md5", null ],
      [ "0.2.0 - 2026-12-30", "md__c_h_a_n_g_e_l_o_g.html#autotoc_md6", null ],
      [ "0.1.0 - 2026-12-30", "md__c_h_a_n_g_e_l_o_g.html#autotoc_md7", null ]
    ] ],
    [ "Benchmarks", "md_doc_2_benchmark.html", [
      [ "Environment", "md_doc_2_benchmark.html#autotoc_md9", null ],
      [ "Collectors Benchmark Results", "md_doc_2_benchmark.html#autotoc_md10", null ],
      [ "Results on Linux With GCC", "md_doc_2_benchmark.html#autotoc_md11", null ],
      [ "Operations of Stream and UBStream", "md_doc_2_benchmark.html#autotoc_md12", null ],
      [ "Parallel Streams", "md_doc_2_benchmark.html#autotoc_md13", null ],
      [ "Running the Benchmarks", "md_doc_2_benchmark.html#autotoc_md14", null ]
    ] ],
    [ "Comparison With Loops and C++ Ranges", "md_doc_2_comparison.html", [
      [ "In Short", "md_doc_2_comparison.html#autotoc_md18", null ],
      [ "Benchmarks", "md_doc_2_comparison.html#autotoc_md19", [
        [ "Sequential", "md_doc_2_comparison.html#autotoc_md16", null ],
        [ "Parallel", "md_doc_2_comparison.html#autotoc_md17", null ],
        [ "1 Million Elements, in Milliseconds", "md_doc_2_comparison.html#autotoc_md20", null ],
        [ "1 Million Elements in Order, in Milliseconds", "md_doc_2_comparison.html#autotoc_md21", null ],
        [ "Limiting, Combining and Grouping 1 Million Elements, in Milliseconds", "md_doc_2_comparison.html#autotoc_md22", null ],
        [ "10 Elements, in Nanoseconds", "md_doc_2_comparison.html#autotoc_md23", null ],
        [ "On Linux With GCC", "md_doc_2_comparison.html#autotoc_md24", null ],
        [ "Sequential and Parallel", "md_doc_2_comparison.html#autotoc_md25", null ]
      ] ],
      [ "What Ranges Offer", "md_doc_2_comparison.html#autotoc_md26", null ],
      [ "Correctness", "md_doc_2_comparison.html#autotoc_md27", [
        [ "Pitfalls of Each Style", "md_doc_2_comparison.html#autotoc_md28", null ],
        [ "Several Threads", "md_doc_2_comparison.html#autotoc_md29", null ]
      ] ],
      [ "Pros and Cons", "md_doc_2_comparison.html#autotoc_md30", null ],
      [ "Running the Comparison", "md_doc_2_comparison.html#autotoc_md31", null ]
    ] ],
    [ "User Guide", "md_doc_2_user_guide.html", [
      [ "Introduction", "md_doc_2_user_guide.html#autotoc_md33", [
        [ "Setup", "md_doc_2_user_guide.html#autotoc_md34", null ],
        [ "Stream or UBStream", "md_doc_2_user_guide.html#autotoc_md35", null ]
      ] ],
      [ "Creating Streams", "md_doc_2_user_guide.html#autotoc_md36", [
        [ "From iterators", "md_doc_2_user_guide.html#autotoc_md37", null ],
        [ "From streamable collections", "md_doc_2_user_guide.html#autotoc_md38", null ],
        [ "Using a stream several times", "md_doc_2_user_guide.html#autotoc_md39", null ],
        [ "Storing a chain", "md_doc_2_user_guide.html#autotoc_md40", null ],
        [ "Keeping a copy with view", "md_doc_2_user_guide.html#autotoc_md41", null ],
        [ "From a file", "md_doc_2_user_guide.html#autotoc_md42", null ],
        [ "From a range or a function", "md_doc_2_user_guide.html#autotoc_md43", null ],
        [ "From your own source", "md_doc_2_user_guide.html#autotoc_md44", null ]
      ] ],
      [ "Transformations", "md_doc_2_user_guide.html#autotoc_md45", [
        [ "Map", "md_doc_2_user_guide.html#autotoc_md46", null ],
        [ "Filter", "md_doc_2_user_guide.html#autotoc_md47", null ],
        [ "Skip", "md_doc_2_user_guide.html#autotoc_md48", null ],
        [ "Limit", "md_doc_2_user_guide.html#autotoc_md49", null ],
        [ "Take While, Take Until and Skip While", "md_doc_2_user_guide.html#autotoc_md50", null ],
        [ "Scan", "md_doc_2_user_guide.html#autotoc_md51", null ],
        [ "Distinct Until Changed", "md_doc_2_user_guide.html#autotoc_md52", null ],
        [ "Peek", "md_doc_2_user_guide.html#autotoc_md53", null ],
        [ "Concat With and Start With", "md_doc_2_user_guide.html#autotoc_md54", null ],
        [ "Zip With", "md_doc_2_user_guide.html#autotoc_md55", null ],
        [ "Index", "md_doc_2_user_guide.html#autotoc_md56", null ],
        [ "Default If Empty", "md_doc_2_user_guide.html#autotoc_md57", null ],
        [ "Repeat", "md_doc_2_user_guide.html#autotoc_md58", null ],
        [ "Distinct", "md_doc_2_user_guide.html#autotoc_md59", null ],
        [ "Sorted", "md_doc_2_user_guide.html#autotoc_md60", null ],
        [ "Reverse", "md_doc_2_user_guide.html#autotoc_md61", null ],
        [ "Flatten", "md_doc_2_user_guide.html#autotoc_md62", null ],
        [ "Sliding Window", "md_doc_2_user_guide.html#autotoc_md63", null ],
        [ "Fixed Window", "md_doc_2_user_guide.html#autotoc_md64", null ],
        [ "Buffer", "md_doc_2_user_guide.html#autotoc_md65", null ],
        [ "Buffer Until and Buffer While", "md_doc_2_user_guide.html#autotoc_md66", null ]
      ] ],
      [ "Reductions", "md_doc_2_user_guide.html#autotoc_md67", [
        [ "Reduce", "md_doc_2_user_guide.html#autotoc_md68", null ],
        [ "Sum and Count", "md_doc_2_user_guide.html#autotoc_md69", null ],
        [ "Min and Max", "md_doc_2_user_guide.html#autotoc_md70", null ],
        [ "Match", "md_doc_2_user_guide.html#autotoc_md71", null ],
        [ "Head, Tail and Find", "md_doc_2_user_guide.html#autotoc_md72", null ],
        [ "For Each", "md_doc_2_user_guide.html#autotoc_md73", null ],
        [ "Containers", "md_doc_2_user_guide.html#autotoc_md74", null ],
        [ "Grouped By", "md_doc_2_user_guide.html#autotoc_md75", null ]
      ] ],
      [ "Parallel Streams", "md_doc_2_user_guide.html#autotoc_md76", [
        [ "When to use it", "md_doc_2_user_guide.html#autotoc_md77", null ],
        [ "What runs in parallel", "md_doc_2_user_guide.html#autotoc_md78", null ],
        [ "Writing safe functions", "md_doc_2_user_guide.html#autotoc_md79", null ],
        [ "Exceptions", "md_doc_2_user_guide.html#autotoc_md80", null ],
        [ "Using your own thread pool", "md_doc_2_user_guide.html#autotoc_md81", null ],
        [ "Linking", "md_doc_2_user_guide.html#autotoc_md82", null ]
      ] ],
      [ "Tips for Speed", "md_doc_2_user_guide.html#autotoc_md83", null ],
      [ "Collectors", "md_doc_2_user_guide.html#autotoc_md84", [
        [ "Group by", "md_doc_2_user_guide.html#autotoc_md85", [
          [ "Group by on Single Column", "md_doc_2_user_guide.html#autotoc_md86", null ],
          [ "Group by on Several Columns", "md_doc_2_user_guide.html#autotoc_md87", null ],
          [ "Process the groups", "md_doc_2_user_guide.html#autotoc_md88", null ],
          [ "Cascading Group by", "md_doc_2_user_guide.html#autotoc_md89", null ]
        ] ],
        [ "Partitioning by", "md_doc_2_user_guide.html#autotoc_md90", null ],
        [ "Mapping", "md_doc_2_user_guide.html#autotoc_md91", null ],
        [ "Collecting and Then", "md_doc_2_user_guide.html#autotoc_md92", null ],
        [ "Joining string", "md_doc_2_user_guide.html#autotoc_md93", null ],
        [ "Counting", "md_doc_2_user_guide.html#autotoc_md94", null ],
        [ "Summing", "md_doc_2_user_guide.html#autotoc_md95", null ],
        [ "Averaging", "md_doc_2_user_guide.html#autotoc_md96", null ],
        [ "Smallest and largest", "md_doc_2_user_guide.html#autotoc_md97", null ],
        [ "Reducing", "md_doc_2_user_guide.html#autotoc_md98", null ],
        [ "Collect as containers", "md_doc_2_user_guide.html#autotoc_md99", [
          [ "Collect as any container", "md_doc_2_user_guide.html#autotoc_md100", null ],
          [ "Collect as map", "md_doc_2_user_guide.html#autotoc_md101", null ]
        ] ],
        [ "Write your own Collector", "md_doc_2_user_guide.html#autotoc_md102", null ]
      ] ],
      [ "Common Mistakes", "md_doc_2_user_guide.html#autotoc_md103", null ]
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
"md_doc_2_user_guide.html#autotoc_md81",
"structaalbatross_1_1utils_1_1iterators_1_1_iterator.html#ae7d4c06a517525d031efe1f4614a364e",
"structaalbatross_1_1utils_1_1streams_1_1_stream.html#ab7c50438e77c54a604022b8af92ca9db"
];

var SYNCONMSG = 'click to disable panel synchronisation';
var SYNCOFFMSG = 'click to enable panel synchronisation';