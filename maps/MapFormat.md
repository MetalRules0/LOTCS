## Map Format
The map format uses the LevelHeader Struct At the beginning, of the file, and The rest of the data should be interpreted as is in the code

## Memory Allocation
Make sure to Set map_OffsetAddr to the address you allocate the file to using VirtualAlloc
When you load a file Make sure to allocate it using Virtualalloc
The rest of the file should just be copied to memory as is, no decoding anything

## How it Works?

The map is divided up into sections
Each section is pointed to by an offset which says how far from the base address is each section and the size determines how much of each struct is in that section
In the first part its collision tiles which is pointed to by the offset, and the render tile section is the same way, 

## Important stuff

Make sure to use the .wld file extension for the maps
