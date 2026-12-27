/**
 * Filesystem helpers

 * Copyright (C) 2005, 2007, 2008, 2009  Sylvain Beucler

 * This file is part of GNU FreeDink

 * GNU FreeDink is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 3 of the
 * License, or (at your option) any later version.

 * GNU FreeDink is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.

 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see
 * <http://www.gnu.org/licenses/>.
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>  /* strcasecmp */
#include <dirent.h>
#include <errno.h>

/* stat(2) */
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef FREEDINK_PS5
#include <fcntl.h>
#include <stddef.h>
/* Use the native kernel directory API instead of the incompatible libc DIR API. */
extern "C" void fd_checkpoint(const char *);
static int ps5_match_entry(const char *parent, char *name)
{
  int fd = open(parent, O_RDONLY | O_DIRECTORY);
  if (fd < 0) return 0;
  alignas(16384) static char buffer[65536];
  long base = 0;
  int found = 0;
  const size_t len = strlen(name);
  for (;;) {
    int n = getdirentries(fd, buffer, sizeof(buffer), &base);
    if (n <= 0 || n > (int)sizeof(buffer)) break;
    size_t pos = 0;
    while (pos < (size_t)n) {
      if ((size_t)n-pos < offsetof(struct dirent,d_name)+1) goto done;
      const struct dirent *e = reinterpret_cast<const struct dirent *>(buffer+pos);
      size_t rec = e->d_reclen;
      if (rec < offsetof(struct dirent,d_name)+1 || rec > (size_t)n-pos) goto done;
      size_t avail = rec - offsetof(struct dirent,d_name);
      if (memchr(e->d_name, 0, avail) && strlen(e->d_name)==len && !strcasecmp(name,e->d_name)) {
        memcpy(name,e->d_name,len); found=1; goto done;
      }
      pos += rec;
    }
  }
done:
  { int saved=errno; close(fd); errno=saved; }
  return found;
}
#endif


#include "SDL.h"
#ifdef HAVE_LIBZIP
#  include "SDL_rwops_libzip.h"
#else
#  ifdef HAVE_ZZIPLIB
#include "SDL_rwops_zzip.h"
#  endif
#endif

#include "paths.h"

#if defined _WIN32 || defined __WIN32__ || defined __CYGWIN__ || defined __EMX__ || defined __DJGPP__
#else
/* Returns a pointer to the end of the current path element (file or
   directory) */
static char*
end_of_elt(char *str)
{
  char *p = str;
  while ((*p != '/') && (*p != '\\') && (*p != '\0'))
    p++;
  return p;
}
#endif

/**
 * Look for filename case-insensitively, to mimic MS Woe's
 * case-insensitive file system. It modifies the 'filename' buffer
 * in-place. Also converts '\' to '/'. I REPEAT: the filename buffer
 * is modified, so it cannot be "a constant string", or you'll get a
 * segfault. */
void
ciconvert (char *filename)
{
#if defined _WIN32 || defined __WIN32__ || defined __CYGWIN__ || defined __EMX__ || defined __DJGPP__
  return;
#else
  /* Parse all the directories that composes filename */
  char *cur_dir = NULL;
  char *pcur_elt, *pend_of_elt, *pend_of_cur_dir;
  int error = 0;
  
  /* First simply try to open the file, constant complexity. Permits
     decent speed for careful authors who write exact filenames. */
#ifdef FREEDINK_PS5
  if (!filename || !*filename) return;
  for (char *p=filename; *p; ++p) if (*p == '\\') *p='/';
  int fd = open(filename, O_RDONLY);
  if (fd >= 0) { close(fd); return; }
#else
  FILE *f;
  if ((f = fopen(filename, "r")) != NULL)
    {
      fclose(f);
      return;
    }

#endif
  /* Else, check each path element of the filename */
  /* No need to support volumes ("C:\"...) because this function
     already returned in case-insensitive environments (woe&dos) */
  if (filename[0] == '/')
    {
      cur_dir = (char*)malloc(strlen("/") + strlen(filename) + 1);
      if (!cur_dir) return;
      strcpy(cur_dir, "/");
      pend_of_cur_dir = cur_dir + 1;
    }
  else
    {
      cur_dir = (char*)malloc(strlen("./") + strlen(filename) + 1);
      if (!cur_dir) return;
      strcpy(cur_dir, "./");
      pend_of_cur_dir = cur_dir + 2;
    }
  pcur_elt = filename;
  do
    {
      char end_of_elt_backup;

      /* skip leading or multiple slashes */
      while (*pcur_elt == '/' || *pcur_elt == '\\')
	{
	  *pcur_elt = '/';
	  pcur_elt++;
	}

      pend_of_elt = end_of_elt(pcur_elt);
      end_of_elt_backup = *pend_of_elt;
      *pend_of_elt = '\0';
      /* pcur_elt is now a \0-terminated string containing the current
	 path element. */
      
      /* Now check if there's a matching entry in the directory */
      DIR *list;
      struct dirent *entry;
      int found = 0;
      
#ifdef FREEDINK_PS5
      /* Exact-case components need no directory enumeration. */
      char *candidate = (char*)malloc(strlen(cur_dir)+strlen(pcur_elt)+1);
      if (candidate) {
        strcpy(candidate,cur_dir); strcat(candidate,pcur_elt);
        struct stat st;
        found = stat(candidate,&st)==0;
        free(candidate);
      }
      if (!found) found = ps5_match_entry(cur_dir,pcur_elt);
#else
      list = opendir (cur_dir);
      if (list != NULL)
	{
	  /* note: we may want to sort list first */
	  while ((entry = readdir (list)) != NULL && !found)
	    {
	      if (strcasecmp(pcur_elt, entry->d_name) == 0)
		{
		  /* Good case-insensitive match: replace the
		     user-provided filename with it */
		  strcpy(pcur_elt, entry->d_name);
		  found = 1;
		}
		}
	  closedir (list);
	}
      else if (errno == EACCES)
	{
	  /* Maybe attempting to read a private prefix dir such as
	     /data/data on Android, try to use it as-is. */
	  found = 1;
	}
#endif
      if (!found)
	error = 1;

      /* Prepare parsing next path element, unless the current element
	 was the last one */
      if (end_of_elt_backup != '\0')
	{
	  *pend_of_elt = '/'; /* restore */

	  /* Prepare next directory */
	  {
	    int cur_elt_len = pend_of_elt - pcur_elt;
	    strncpy(pend_of_cur_dir, pcur_elt, cur_elt_len + 1);
	    pend_of_cur_dir += cur_elt_len + 1;
	    *pend_of_cur_dir = '\0';
	  }
	  
	  /* go to the next path element */
	  pcur_elt = pend_of_elt + 1;
	}
    }
  while(*pend_of_elt != '\0' && !error);
  free(cur_dir);

  /* If there was an error, we return a half-converted path (maybe the
     file didn't exist yet, but leading directories still needed to be
     converted); otherwise, filename contains the fully-converted
     path, ready to be opened on a case-sensitive filesystem. */
#endif /* !_WIN32 */
}

/**
 * Does this file exist and can be opened?
 * Note: this is case-sensitive.
 */
int exist(const char *name)
{
#ifdef FREEDINK_PS5
  if (!name) return 0;
  int fd = open(name, O_RDONLY);
  if (fd < 0) return 0;
  close(fd);
  return 1;
#else
  FILE *fp = fopen(name, "rb");
  if (!fp)
    return 0;
  fclose(fp);
  return 1;
#endif
}

/**
 * Is it a directory that exists?
 */
int is_directory(const char *name)
{
  if (!name) return 0;
  char *tmp_filename = strdup(name);
  if (!tmp_filename) return 0;
  int accessible = 0;
  int retval = 0;

  struct stat buf;
  /* ciconvert(tmp_filename); */
  accessible = stat(tmp_filename, &buf);
  free(tmp_filename);

  if (accessible < 0)
    retval = 0;
  else
    retval = S_ISDIR(buf.st_mode);

  return retval;
}

/**
 * So-called "portable" dirname - that is, it supports backslash and
 * forward-slash. That way, it can process filenames from dink.ini, in
 * particular. Return a newly allocated string.
 */
char*
pdirname (const char* filename)
{
  if (!filename) return NULL;
  char *retval = strdup(filename);
  if (!retval) return NULL;
  char *pc = retval + strlen(retval);
  while (pc >= retval && *pc != '/' && *pc != '\\')
    pc--;
  if (pc >= retval)
    *pc = '\0';
  return retval;
}


/**
 * Read integer portably (same result with MSB and LSB
 * endianness). Source data is a file with little-endian data.
 */
int read_lsb_int(FILE *f)
{
  unsigned char buf[4];
  fread(buf, 4, 1, f);
  return (buf[3] << 24) | (buf[2] << 16) | (buf[1] << 8) | (buf[0]);
}


/**
 * Write integer portably (same result with MSB and LSB
 * endianness). Will write little-endian data to file.
 */
void write_lsb_int(int n, FILE *f)
{
  unsigned char buf[4];
  buf[0] = n & 0xFF;
  buf[1] = (n >> (1*8)) & 0xFF;
  buf[2] = (n >> (2*8)) & 0xFF;
  buf[3] = (n >> (3*8)) & 0xFF;
  fwrite(buf, 4, 1, f);
}

/**
 * Read unsigned integer portably (same result with MSB and LSB
 * endianness). Source data is a file with little-endian data.
 */
unsigned int read_lsb_uint(FILE *f)
{
  unsigned char buf[4];
  fread(buf, 4, 1, f);
  return (buf[3] << 24) | (buf[2] << 16) | (buf[1] << 8) | (buf[0]);
}

/**
 * Write integer portably (same result with MSB and LSB
 * endianness). Will write little-endian data to file.
 */
void write_lsb_uint(unsigned int n, FILE *f)
{
  unsigned char buf[4];
  buf[0] = n & 0xFF;
  buf[1] = (n >> (1*8)) & 0xFF;
  buf[2] = (n >> (2*8)) & 0xFF;
  buf[3] = (n >> (3*8)) & 0xFF;
  fwrite(buf, 4, 1, f);
}


/**
 * Read short portably (same result with MSB and LSB
 * endianness). Source data is a file with little-endian data.
 */
short read_lsb_short(FILE *f)
{
  unsigned char buf[2];
  fread(buf, 2, 1, f);
  return (buf[1] << 8) | (buf[0]);
}


/**
 * Write short portably (same result with MSB and LSB
 * endianness). Will write little-endian data to file.
 */
void write_lsb_short(short n, FILE *f)
{
  unsigned char buf[2];
  buf[0] = n & 0xFF;
  buf[1] = (n >> (1*8)) & 0xFF;
  fwrite(buf, 2, 1, f);
}
