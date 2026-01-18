 gcc -no-pie dj.tab.o ast.o symtbl.o typecheck.o codegen.c -o djc
 ./djc 1.dj
 ./sim-dism ./1.dism