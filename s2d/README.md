1) Make sure all the three files "smart_compile.py", "dataloader_lattice_analysis.py" and "dataLoaderExtractor.py" files in the same directory
2) Import the "smart_compile" method from the "smart_compile.py" file in your model training code (source code)
3) Wrap the pytorch model with the smart_compile function
	example: smart_compile(model, verbose=False);
4) Run your source code



*************************************Additional info*****************************
1) I've added the sample example code using the "smart_compile" method in the smart_compile.py file itself under the main function.
	example: smart_compile(model, verbose=False);
2) So you can run the smart_compile.py directly (before that, run the command: "pip install torch torchvision" to install dependencies)
	example: python smart_compile.py



*************************************Running benchmark*****************************
1) Added one python script file for running different model with different datasets in the "s2dbenchmark.py" file
2) Run the following cmds to install all the dependencies:
	cmd: pip install torch torchvision torchaudio transformers datasets accelerate
	(Note: while running if any dependencies error occurs, please install it and run it again).
3) Run the benchmark:
	cmd: python s2dbenchmark.py