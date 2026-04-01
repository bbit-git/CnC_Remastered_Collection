/*
** Red Alert — RawFileClass POSIX implementation.
** Based on CNC modernized rawfile.cpp, extended with RA-specific methods
** (Bias, Raw_Seek, Get_Date_Time, Set_Date_Time).
*/

#include "function.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>

#include "rawfile.h"


/***********************************************************************************************
 * RawFileClass::Error -- Handles displaying a file error message.                             *
 *=============================================================================================*/
void RawFileClass::Error(int error, int canretry, char const * filename)
{
	(void)canretry;
	fprintf(stderr, "File error %d (%s)", error, strerror(error));
	if (filename) {
		fprintf(stderr, " on '%s'", filename);
	}
	fprintf(stderr, "\n");
}


/***********************************************************************************************
 * RawFileClass::RawFileClass -- Simple constructor for a file object.                         *
 *=============================================================================================*/
RawFileClass::RawFileClass(char const *filename) :
	Rights(0),
	BiasStart(0),
	BiasLength(-1),
	Handle(-1),
	Filename(0),
	Date(0),
	Time(0),
	Allocated(false)
{
	Set_Name(filename);
}


/***********************************************************************************************
 * RawFileClass::Set_Name -- Manually sets the name for a file object.                         *
 *=============================================================================================*/
char const * RawFileClass::Set_Name(char const *filename)
{
	if (Filename && Allocated) {
		free((char *)Filename);
		*(char const **)&Filename = 0;
		Allocated = false;
	}

	if (filename) {
		*(char const **)&Filename = strdup(filename);
		if (Filename) {
			Allocated = true;
		}
	}
	return(Filename);
}


/***********************************************************************************************
 * RawFileClass::RawFileClass -- Copy constructor.                                             *
 *=============================================================================================*/
RawFileClass::RawFileClass(RawFileClass const & f) :
	Rights(0),
	BiasStart(0),
	BiasLength(-1),
	Handle(-1),
	Filename(0),
	Date(0),
	Time(0),
	Allocated(false)
{
	Set_Name(f.Filename);
}


/***********************************************************************************************
 * RawFileClass::operator = -- Assignment operator.                                            *
 *=============================================================================================*/
RawFileClass & RawFileClass::operator = (RawFileClass const & f)
{
	if (this != &f) {
		Close();
		Set_Name(f.Filename);
	}
	return *this;
}


/***********************************************************************************************
 * RawFileClass::Create -- Creates an empty file.                                              *
 *=============================================================================================*/
int RawFileClass::Create(void)
{
	Close();
	if (Open(WRITE)) {
		Close();
		return(true);
	}
	return(false);
}


/***********************************************************************************************
 * RawFileClass::Delete -- Deletes the file from disk.                                         *
 *=============================================================================================*/
int RawFileClass::Delete(void)
{
	Close();
	if (Filename) {
		return(unlink(Filename) == 0);
	}
	return(false);
}


/***********************************************************************************************
 * RawFileClass::Is_Available -- Checks if the file exists and can be opened.                  *
 *=============================================================================================*/
int RawFileClass::Is_Available(int forced)
{
	(void)forced;
	if (Is_Open()) return(true);
	if (!Filename) return(false);

	int fd = open(Filename, O_RDONLY);
	if (fd >= 0) {
		close(fd);
		return(true);
	}
	return(false);
}


/***********************************************************************************************
 * RawFileClass::Open -- Opens the file with specified access rights.                          *
 *=============================================================================================*/
int RawFileClass::Open(int rights)
{
	Close();
	Rights = rights;

	int flags = 0;
	mode_t mode = S_IRUSR | S_IWUSR | S_IRGRP | S_IROTH;

	switch (rights) {
		case READ:
			flags = O_RDONLY;
			break;

		case WRITE:
			flags = O_WRONLY | O_CREAT | O_TRUNC;
			break;

		case READ|WRITE:
			flags = O_RDWR | O_CREAT;
			break;

		default:
			errno = EINVAL;
			Error(errno, false, Filename);
			return(false);
	}

	Handle = open(Filename, flags, mode);
	if (Handle < 0) {
		Error(errno, false, Filename);
		return(false);
	}

	/*
	**	If a bias has been set, seek to the bias start position.
	*/
	if (BiasStart || BiasLength != -1) {
		Seek(0, SEEK_SET);
	}

	return(true);
}

int RawFileClass::Open(char const *filename, int rights)
{
	Set_Name(filename);
	return Open(rights);
}


/***********************************************************************************************
 * RawFileClass::Close -- Closes the file.                                                     *
 *=============================================================================================*/
void RawFileClass::Close(void)
{
	if (Is_Open()) {
		close(Handle);
		Handle = -1;
	}
}


/***********************************************************************************************
 * RawFileClass::Read -- Reads bytes into buffer.                                              *
 *=============================================================================================*/
long RawFileClass::Read(void *buffer, long size)
{
	int opened = false;

	if (!buffer || !size) return(0);

	if (!Is_Open()) {
		if (!Open(READ)) return(0);
		opened = true;
	}

	/*
	**	Limit read to bias length if applicable.
	*/
	if (BiasLength != -1) {
		int maxread = BiasLength - (Raw_Seek(0, SEEK_CUR) - BiasStart);
		if (maxread < 0) maxread = 0;
		if (size > maxread) size = maxread;
	}

	long total = 0;
	while (size > 0) {
		ssize_t got = read(Handle, buffer, size);
		if (got <= 0) break;
		total += got;
		size -= got;
		buffer = (char*)buffer + got;
	}

	if (opened) Close();
	return(total);
}


/***********************************************************************************************
 * RawFileClass::Write -- Writes data to file.                                                 *
 *=============================================================================================*/
long RawFileClass::Write(void const *buffer, long size)
{
	int opened = false;

	if (!buffer || !size) return(0);

	if (!Is_Open()) {
		if (!Open(WRITE)) return(0);
		opened = true;
	}

	long total = 0;
	while (size > 0) {
		ssize_t wrote = write(Handle, buffer, size);
		if (wrote <= 0) break;
		total += wrote;
		size -= wrote;
		buffer = (const char*)buffer + wrote;
	}

	if (opened) Close();
	return(total);
}


/***********************************************************************************************
 * RawFileClass::Seek -- Repositions the file pointer (bias-aware).                            *
 *=============================================================================================*/
long RawFileClass::Seek(long pos, int dir)
{
	if (Is_Open()) {
		/*
		**	Adjust seek based on bias.
		*/
		switch (dir) {
			case SEEK_SET:
				pos += BiasStart;
				break;

			case SEEK_CUR:
				break;

			case SEEK_END:
				if (BiasLength != -1) {
					pos = BiasStart + BiasLength + pos;
					dir = SEEK_SET;
				}
				break;
		}

		long result = lseek(Handle, pos, dir);
		if (result == -1) {
			Error(errno, false, Filename);
			return(0);
		}
		return(result - BiasStart);
	}
	return(0);
}


/***********************************************************************************************
 * RawFileClass::Raw_Seek -- Performs a seek on the unbiased file.                             *
 *=============================================================================================*/
long RawFileClass::Raw_Seek(long pos, int dir)
{
	if (Is_Open()) {
		long result = lseek(Handle, pos, dir);
		if (result == -1) {
			Error(errno, false, Filename);
			return(0);
		}
		return(result);
	}
	return(0);
}


/***********************************************************************************************
 * RawFileClass::Size -- Returns file size in bytes (bias-aware).                              *
 *=============================================================================================*/
long RawFileClass::Size(void)
{
	int opened = false;

	if (!Is_Open()) {
		if (!Open(READ)) return(0);
		opened = true;
	}

	if (BiasLength != -1) {
		if (opened) Close();
		return(BiasLength);
	}

	long oldpos = Raw_Seek(0, SEEK_CUR);
	long size = Raw_Seek(0, SEEK_END);
	Raw_Seek(oldpos, SEEK_SET);

	if (opened) Close();
	return(size - BiasStart);
}


/***********************************************************************************************
 * RawFileClass::Bias -- Sets a sub-region bias on the file.                                   *
 *=============================================================================================*/
void RawFileClass::Bias(int start, int length)
{
	if (start == 0) {
		BiasStart = 0;
		BiasLength = -1;
	} else {
		BiasStart += start;
		if (length != -1) {
			BiasLength = length;
		}

		/*
		**	If the file is open, seek to the new bias position.
		*/
		if (Is_Open()) {
			Raw_Seek(BiasStart, SEEK_SET);
		}
	}
}


/***********************************************************************************************
 * RawFileClass::Get_Date_Time -- Returns the date/time of the file.                           *
 *=============================================================================================*/
unsigned long RawFileClass::Get_Date_Time(void)
{
	struct stat st;
	if (Filename && stat(Filename, &st) == 0) {
		return (unsigned long)st.st_mtime;
	}
	return 0;
}


/***********************************************************************************************
 * RawFileClass::Set_Date_Time -- Sets the date and time of the file.                          *
 *=============================================================================================*/
bool RawFileClass::Set_Date_Time(unsigned long datetime)
{
	(void)datetime;
	/* Not implemented for POSIX port — original used _dos_setftime */
	return false;
}
