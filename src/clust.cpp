//============================================================================
// Name        : EM_clust.cpp
// Author      : Mon
// Version     :
// Copyright   : Your copyright notice
// Description : Hello World in C++, Ansi-style
//============================================================================

#include <stdio.h>
#include <string.h>
#include <iostream>

#include <cli/CmdLine.h>
#include <libtools/include/checked_io.h>
using namespace TCLAP;

typedef struct
{
	int i; // Index
	float v; // value
	int n; // number of elements
	int owner; // cluster index
} myhash;

#define FILENAME 300
#define swap(a,b,t) ((t)=(a),(a)=(b),(b)=(t))

// Shows a triangular packed matrix (standard output)
void show_matrix(float *matrix, int size, const char *name=NULL);
// Reading a triangular packed matrix (into memory) from BINARY file. (Huge)
// Allocates memory (if *p_matrix == NULL) and returns the matrix size (in "*p_size")
void read_matrix(float **p_matrix, int *p_size, char *name);
// Read some column from a text-file
void read_column(float **p_data, int size, int col, char *name);
// Quick-sort recursive routine to sort everything in between `low' <-> `high'
void quicksort(myhash **arr, int low, int high);

typedef struct
{
	bool debug;
	char input[FILENAME];
	char output[FILENAME];
	char score_file[FILENAME];
	int score_col, rmsd_col, nclust;
	float rmsd_thr;
} options;

// Command line of clust: similarity matrix, output file, score file and columns, and either an RMSD
// threshold or a number of clusters (not both).
static void parse_options(int argc, char *argv[], options &opt)
{
	std::string temp;
	chacon::CmdLine cmd("clust", "EM_clust: clustering of models from a similarity matrix", "1.02" );

	// COMMAND-LINE PARSER:
	try {
		//
		// Define required arguments no labeled
		//
		UnlabeledValueArg<std::string> Input("similarity","Input similarity matrix in binary or plain text format with three rows: <i> <j> <similarity>", true, "default","bin/txt");
		cmd.add( Input );

		UnlabeledValueArg<std::string> Output("clusters","Output plain-text file with clustering information", true, "default","txt");
		cmd.add( Output );

		// Optional arguments
		SwitchArg Debug("","debug", "Dump debug info (default=disabled)", false);
		cmd.add( Debug );

		ValueArg<float> RMSD_thr("r","rmsd_thr", "RMSD threshold for clustering (default=0.5)",false,0.5,"float");
		cmd.add( RMSD_thr );

		ValueArg<int> RmsdColumn("","rmsd_column", "Number of column to get RMSDs from scores-file (default=4)",false,4,"int");
		cmd.add( RmsdColumn );

		ValueArg<int> ScoreColumn("","score_column", "Number of column to get scores from scores-file (default=2)",false,2,"int");
		cmd.add( ScoreColumn );

		ValueArg<int> NClust("n","n_clusters", "Number of clusters. By default, selected according to the rmsd_thr option.",false,0,"int");
		cmd.add( NClust );

		ValueArg<std::string> ScoreFile("","score_file", "Score file in plain-text format: <loop_index> <score>\n",false,"score_file","string");
		cmd.add( ScoreFile );

		// Parse the command line.
		cmd.parse(argc,argv);

		strcpy(opt.input,((temp=Input.getValue()).c_str()));
		strcpy(opt.output,((temp=Output.getValue()).c_str()));
		strcpy(opt.score_file,((temp=ScoreFile.getValue()).c_str()));
		opt.score_col = ScoreColumn.getValue();
		opt.rmsd_col = RmsdColumn.getValue();
		if(NClust.isSet() && RMSD_thr.isSet())
		{
			fprintf(stderr,"Sorry, setting number of clusters and rmsd threshold at the same time is not possible!\n");
			exit(1);
		}
		opt.nclust = NClust.getValue();
		opt.rmsd_thr = RMSD_thr.getValue();
		opt.debug = Debug.isSet();
	}
	catch ( ArgException& e )
	{
		std::cout << "  Error->" << e.error() << " " << e.argId() << std::endl;
	}
}

// Makes element "j" a member of the cluster of "head" if it is free and close enough
static void try_to_own(myhash *data, int j, float similarity, float rmsd_thr, myhash *head)
{
	if(data[j].owner < 0 && similarity < rmsd_thr)
	{
		data[j].owner = head->i; // Now "j" element is accepted in the cluster
		data[j].n = -1; // Now "j" element is owned
		head->n ++; // Counting the number of owned elements
	}
}

// Walks the elements from best to worst energy: each one not yet assigned heads
// a new cluster and takes every free element closer than rmsd_thr
static void assign_clusters(const float *sim, myhash *data, myhash **pdata, int size, float rmsd_thr)
{
	int m = 0; // cluster counter
	for(int n=0; m<size && n<size; n++)
	{
		if(pdata[n]->owner >= 0) // only those not assigned yet would be either assigned or cluster representatives...
			continue;

		int i = pdata[n]->i; // Get cluster index
		pdata[n]->n = 1; // Cluster's "cluster" field stores the number of elements owned

		for(int j=0; j<i; j++) // Iter all elements (column of similarity matrix --> screen rows)
			try_to_own(data, j, sim[ j + i*(i+1)/2 ], rmsd_thr, pdata[n]);

		for(int j=i+1; j<size; j++) // Iter all elements (row of similarity matrix --> screen cols)
			try_to_own(data, j, sim[ i + j*(j+1)/2 ], rmsd_thr, pdata[n]);
		m++;
	}
}

// Number of cluster representatives (entries with n >= 0).
static int count_clusters(myhash **pdata, int size)
{
	int count = 0;
	for(int n = 0; n<size; n++)
		if(pdata[n]->n >= 0)
			count++;
	return count;
}

// Bisects the RMSD threshold until the requested number of clusters comes out
// (at most 50 iterations). Returns the number of iterations.
static int cluster_to_count(const float *sim, myhash *data, myhash **pdata, int size, int nclust, float &rmsd_thr)
{
	int iter_cont = 0;
	int curr_nc = 0; // current number of clusters
	float high_thr,low_thr;
	high_thr = rmsd_thr = 10.0; // Some "big" initial value...
	low_thr = 0; // Some "small" value...

	do {
		printf("%d testing rmsd_thr= %10.6f (low= %10.6f high= %10.6f) ",iter_cont,rmsd_thr, low_thr, high_thr);
		// Reset ownership and number of members records
		for(int i=0; i<size; i++)
		{
			data[i].n = 1; // number of elements in cluster (>= 0 if it is a cluster representative)
			data[i].owner = -1; // not clustered yet
		}

		assign_clusters(sim, data, pdata, size, rmsd_thr);
		curr_nc = count_clusters(pdata, size);

		if(nclust != curr_nc)
		{
			if(curr_nc > nclust)
			{
				low_thr = rmsd_thr;
				rmsd_thr = (high_thr + rmsd_thr)/2;
			}
			else
			{
				high_thr = rmsd_thr;
				rmsd_thr = (low_thr + rmsd_thr)/2;
			}
		}
		printf(" %d clusters!\n",curr_nc);
		iter_cont++;
	} while (nclust != curr_nc && iter_cont < 50);
	return iter_cont;
}

// Writes one line per cluster, best energy first. Returns the number written.
static int write_clusters(const char *output, const myhash *data, myhash **pdata, const float *rmsd, int size, int nclust)
{
	FILE *f_file;
	if( !(f_file = fopen(output, "w") ) )
	{
		printf("I'm sorry, unable to open %s file\nForcing exit\n",output);
		exit(1);
	}

	int icluster=0;
	fprintf(f_file,"#%8s %10s %10s %6s %7s %4s %5s %s\n","Cluster","Score","AvgScore","RMSD","AvgRMSD","#","Head","Members:");
	for(int n=0; icluster<nclust && n<size; n++)
	{
		if(pdata[n]->n < 0)
			continue;

		int mycluster = pdata[n]->i; // Cluster representative index
		float rmsd_avg = rmsd[mycluster];
		float score_avg = pdata[n]->v;
		for(int i=0; i<size; i++) // Computing average RMSD
			if(data[i].owner == mycluster)
			{
				rmsd_avg += rmsd[i];
				score_avg += data[i].v;
			}
		rmsd_avg /= pdata[n]->n;
		score_avg /= pdata[n]->n;
		fprintf(f_file,"%9d %10.3f %10.3f %6.3f %7.3f %4d %5d",icluster+1, pdata[n]->v, score_avg, rmsd[mycluster], rmsd_avg, pdata[n]->n, mycluster+1);
		for(int i=0; i<size; i++)
			if(data[i].owner == mycluster)
				fprintf(f_file," %d",data[i].i+1);
		fprintf(f_file,"\n");
		icluster++;
	}
	fclose(f_file);
	return icluster;
}

// clust: reads the similarity (RMSD) matrix and the scores, sorts the models by score, clusters
// them with the RMSD threshold (or bisects it to reach the requested number of clusters) and writes
// the clusters.
int main(int argc, char *argv[])
{
	options opt;
	parse_options(argc, argv, opt);

	printf("Welcome to the jungle!\n");

	float *sim=NULL;
	int size;
	read_matrix(&sim, &size, opt.input);
	if(opt.debug)
		show_matrix(sim, size, "My matrix");

	// Read some column from a text-file
	float *score=NULL;
	read_column(&score, size, opt.score_col, opt.score_file); // Read scores
	float *rmsd=NULL;
	read_column(&rmsd, size, opt.rmsd_col, opt.score_file);

	myhash *data = (myhash *) malloc(sizeof(myhash) * size);
	myhash **pdata = (myhash **) malloc(sizeof(myhash *) * size);
	for(int i=0; i<size; i++)
	{
		data[i].i = i;
		data[i].v = score[i];
		data[i].n = 1; // number of elements in cluster (>= 0 if it is a cluster representative)
		data[i].owner = -1; // not clustered yet
		pdata[i] = &data[i];
	}

	if(opt.debug)
	{
		for(int i=0; i<size; i++)
			fprintf(stderr,"%3d %3d %10f %3d\n",i,data[i].i,data[i].v, data[i].owner);
		fprintf(stderr,"\n");
	}

	// Sort data by Energy...
	quicksort(pdata, 0, size-1); // Quick sort algorithm

	if(opt.debug)
	{
		for(int i=0; i<size; i++)
			fprintf(stderr,"%3d %3d %10f\n",i+1,pdata[i]->i,pdata[i]->v);
	}

	int nclust = opt.nclust;
	float rmsd_thr = opt.rmsd_thr;
	int iter_cont = 0;
	if(nclust == 0) // Clustering by rmsd_thr
	{
		printf("Simple clustering scheme by best Energy and RMSD threshold (rmsd_thr=%f)\n",rmsd_thr);
		nclust = size;
		assign_clusters(sim, data, pdata, size, rmsd_thr);
	}
	else // Clustering by requesting some fixed number of clusters
	{
		printf("Simple clustering scheme by best Energy and self-adjusted RMSD threshold\n");
		iter_cont = cluster_to_count(sim, data, pdata, size, nclust, rmsd_thr);
	}

	int icluster = write_clusters(opt.output, data, pdata, rmsd, size, nclust);

	fprintf(stdout,"Clusters found: %d, using %f threshold and %d iterations.\n",icluster,rmsd_thr,iter_cont);

	free(sim);
	free(score);
	free(rmsd);
	free(data);
	free(pdata);
	return 0;
}

// #########################################################################
// FUNCTIONS ZONE
// #########################################################################

// Read some column from a text-file
void read_column(float **p_data, int size, int col, char *name)
{
	FILE *f_file;
	float *data;
	char line[150];
	char fmt[150];
	char first;

	if( !(f_file = fopen(name, "r") ) )
	{
		printf("Msg(read_column): I'm sorry, unable to open %s file\nForcing exit\n",name);
		exit(1);
	}

	// allocating memory
	if(*p_data == NULL)
	{
		if( !(data = (float *) malloc( sizeof(float) * size) ) )
		{
			printf("Msg(read_column): I'm sorry, unable to allocate %ld bytes\nForcing exit\n",sizeof(float) * size);
			exit(1);
		}
		else
			*p_data = data;
	}
	else
		data = *p_data;

	strcpy(fmt,"%d");
	for(int i=1; i<col-1; i++)
		strcat(fmt," %*s");
	strcat(fmt," %f");

	int nloop=0,nloop2;
	while( fgets(line, 150, f_file) != NULL )
	{
		sscanf(line,"%c",&first);
		if(first != '#')
		{
			sscanf(line,fmt,&nloop2,&data[nloop]);
			nloop++;
			if(nloop > size)
			{
				fprintf(stderr,"Some mismatch occurred in %s (nloop= %d  size= %d)\n",name,nloop,size);
				exit(1);
			}
		}
	}

	fclose(f_file);
}

// Reading a triangular packed matrix (into memory) from BINARY file. (Huge)
// Allocates memory (if *p_matrix == NULL) and returns the matrix size (in "*p_size")
void read_matrix(float **p_matrix, int *p_size, char *name)
{
	long int i=0;
	long int j=0;
	long int size;
	FILE *f_file;
	float *matrix;

	if( !(f_file = fopen(name, "rb") ) )
	{
		printf("Msg(read_matrix): I'm sorry, unable to open %s file\nForcing exit\n",name);
		exit(1);
	}
	chacon::read_exact(p_size,sizeof(int),1,f_file,"read_matrix"); // getting size
	size = *p_size;

	// allocating memory
	if(*p_matrix == NULL)
	{
		if( !(matrix = (float *) malloc( sizeof(float) * size*(size+1)/2) ) )
		{
			printf("Msg(read_matrix): I'm sorry, unable to allocate %ld bytes\nForcing exit\n",(long int) sizeof(float) * size*(size+1)/2);
			exit(1);
		}
		else
			*p_matrix = matrix;
	}
	else
		matrix = *p_matrix;

	for ( i = 0; i < size; i++ )
		for ( j = i+1; j < size; j++ ) // diagonal excluded
		{
			chacon::read_exact(&matrix[i + j*(j+1)/2],sizeof(float),1,f_file,"read_matrix");
		}
	fclose(f_file);
}

// Shows a triangular packed matrix (standard output)
void show_matrix(float *matrix, int size, const char *name)
{
	int i=0;
	int j=0;
	printf("%s\n",name);
	for ( i = 0; i < size; i++ ) // rows
	{
		for ( j = 0; j < size; j++ ) // columns
		{
			if(j>i)
				printf("%5.2f ",matrix[i + j*(j+1)/2]);
			else
				printf("%5.2f ",0.0);
		}
		printf("\n");
	}
}

// Quick-sort recursive routine to everything in between `low' <-> `high'
void quicksort(myhash **arr, int low, int high)
{
	myhash *y; // dummy variable for swap
	int i = low; // left
	int j = high; // right
	float z = arr[(low + high) / 2]->v; // pivot

	do {
		while(arr[i]->v < z) // find member above
			i++;

		while(arr[j]->v > z) // // find member below
			j--;

		if(i <= j) // Swap two elements
		{
            swap(arr[i],arr[j],y);
			i++;
			j--;
		}
	} while(i <= j);

	// recurse
	if(low < j)
		quicksort(arr, low, j);

	if(i < high)
		quicksort(arr, i, high);
}

