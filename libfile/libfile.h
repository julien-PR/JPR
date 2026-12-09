/*
	Do:
		#define JPR_LIBFILE_IMPLEMENTATION 
	to get access to the lib functions.
	This should be done only one time !
*/


#ifndef JPR_LIBFILE_H
# define JPR_LIBFILE_H

# ifndef JPR_LIBFILE_DEF
#  ifdef JPR_LIBFILE_STATIC
#   if defined(__GNUC__) || defined(__clang__)
#    define JPR_LIBFILE_DEF static __attribute__((unused))
#   else
#    define JPR_LIBFILE_DEF static
#   endif
#  else
#   define JPR_LIBFILE_DEF
#  endif
# endif

# include <stdlib.h>
# include <unistd.h>
# include <fcntl.h>
# include "libstr.h"
# include "libmem.h"

# ifndef LIBFILE_BUFFER_SIZE
#  define LIBFILE_BUFFER_SIZE 1024
# endif

/**
 * @brief Reads data from @a fd until a line feed '\\n' is found, then returns the line.
 * @param sizeptr The size of the returned line in bytes.
 * @return The allocated line, with the line feed '\\n' at its end, or NULL on failure.
 */
JPR_LIBFILE_DEF void	*fileReadLine(int fd, size_t *sizeptr);

/**
 * @brief Reads data from @a fd until nothing's left.
 * @param sizeptr The size of the returned data in bytes.
 * @return The allocated file content, or NULL on failure
 */
JPR_LIBFILE_DEF void	*fileReadFd(int fd, size_t *sizeptr);

/**
 * @brief Opens the file located at @a path, then reads it entirely.
 * @param sizeptr The size of the returned data in bytes.
 * @return The allocated file content, or NULL on failure
 */
JPR_LIBFILE_DEF void	*fileRead(const char *path, size_t *sizeptr);

/**
 * @brief Opens the text file located at @a path, then reads it entirely.
 * @return The allocated text file content, or NULL on failure
 */
JPR_LIBFILE_DEF char	*fileReadText(const char *path);

/**
 * @brief Write @a size bytes from @a data to @a fd.
 * @return The number of written bytes on success, or -1 on failure.
 */
JPR_LIBFILE_DEF ssize_t	fileWrite(int fd, const void *data, size_t size);

/**
 * @brief Creates and opens as read only the file named @a name. If @a name already exists, opens it as read only.
 * @return The file descriptor of the created file on success, or -1 on failure.
 */
JPR_LIBFILE_DEF int	fileCreate(const char *name);

/**
 * @brief Opens the file located at @a path using @a flags.
 * @return The file descriptor of the opened file on success, or -1 on failure.
 */
JPR_LIBFILE_DEF int	fileOpen(const char *path, int flags);

/**
 * @brief Closes every file descriptor in @a fds that is valid.
 * @param n The number of file descriptors in fds.
 */
JPR_LIBFILE_DEF void	fileClose(size_t n, int *fds);

#endif // JPR_LIBFILE_H

#ifdef JPR_LIBFILE_IMPLEMENTATION
# ifndef JPR_LIBFILE_IMPLEMENTATION_DONE
#  define JPR_LIBFILE_IMPLEMENTATION_DONE

void	*fileReadLine(int fd, size_t *sizeptr)
{
	void			*tmp = NULL;
	void			*line = NULL;
	void			*buf = NULL;
	ssize_t			buf_size = 0;
	static void		*data = NULL;
	static size_t	data_size = 0;

	if (sizeptr)
		*sizeptr = 0;
	if (fd < 0 || LIBFILE_BUFFER_SIZE < 0)
		return (NULL);
	while (!memFindFirstByte(data, '\n', data_size))
	{
		buf = malloc(LIBFILE_BUFFER_SIZE);
		if (NULL == buf)
		{
			free(data);
			data = NULL;
			data_size = 0;
			return (NULL);
		}
		buf_size = read(fd, buf, LIBFILE_BUFFER_SIZE);
		if (-1 == buf_size)
		{
			free(buf);
			free(data);
			data = NULL;
			data_size = 0;
			return (NULL);
		}
		if (0 == buf_size)
		{
			line = memDup(data, data_size);
			if (sizeptr)
				*sizeptr = (NULL == line ? 0 : data_size);
			free(buf);
			free(data);
			data = NULL;
			data_size = 0;
			return (line);
		}
		tmp = malloc(data_size + buf_size);
		if (NULL == tmp)
		{
			free(buf);
			free(data);
			data = NULL;
			data_size = 0;
			return (NULL);
		}
		memCopy(tmp, data, data_size);
		memConcat(tmp, buf, data_size, buf_size);
		free(data);
		data = tmp;
		data_size += buf_size;
		free(buf);
	}
	size_t	offset = (char *)memFindFirstByte(data, '\n', data_size) - (char *)data + 1;
	line = memDup(data, offset);
	tmp = memDup((char *)data + offset, data_size - offset);
	if (NULL == line || NULL == tmp)
	{
		free(line);
		free(data);
		data = NULL;
		data_size = 0;
		return (NULL);
	}
	free(data);
	data = tmp;
	data_size -= offset;
	if (sizeptr)
		*sizeptr = offset;
	return (line);
}

void	*fileReadFd(int fd, size_t *sizeptr)
{
	size_t	line_size;
	void	*line;
	size_t	total_size = 0;
	void	*data = NULL;
	void	*tmp;

	if (sizeptr)
		*sizeptr = 0;
	if (fd < 0)
		return (NULL);
	line = fileReadLine(fd, &line_size);
	while (line)
	{
		tmp = data;
		data = realloc(data, total_size + line_size);
		if (NULL == data)
		{
			free(tmp);
			free(line);
			return (NULL);
		}
		memConcat(data, line, total_size, line_size);
		total_size += line_size;
		free(line);
		line = fileReadLine(fd, &line_size);
	}
	if (sizeptr)
		*sizeptr = total_size;
	return (data);
}

void	*fileRead(const char *path, size_t *sizeptr)
{
	int		fd;
	void	*data = NULL;

	if (sizeptr)
		*sizeptr = 0;
	if (NULL == path)
		return (NULL);
	if (0 != access(path, F_OK | R_OK))
		return (NULL);
	fd = open(path, O_RDONLY);
	if (-1 == fd)
		return (NULL);
	data = fileReadFd(fd, sizeptr);
	close(fd);
	return (data);
}

char	*fileReadText(const char *path)
{
	int		fd;
	size_t	size;
	void	*data = NULL;
	char	*text = NULL;

	if (NULL == path)
		return (NULL);
	if (0 != access(path, F_OK | R_OK))
		return (NULL);
	fd = open(path, O_RDONLY);
	if (-1 == fd)
		return (NULL);
	data = fileReadFd(fd, &size);
	close(fd);
	if (NULL == data)
		return (NULL);
	text = malloc(sizeof(char) * (size + 1));
	if (NULL == text)
	{
		free(data);
		return (NULL);
	}
	memCopy(text, data, size);
	memConcat(text, "", size, 1);
	free(data);
	return (text);
}

ssize_t	fileWrite(int fd, const void *data, size_t size)
{
	ssize_t	total_written = 0;

	if (fd < 0 || NULL == data || 0 == size)
		return (0);
	while ((size_t)total_written < size)
	{
		ssize_t	written = write(fd, (char *)data + total_written, size - total_written);
		if (-1 == written)
			return (-1);
		total_written += written;
	}
	return (total_written);
}

int	fileCreate(const char *name)
{
	int	fd;

	if (NULL == name)
		return (-1);
	fd = open(name, O_CREAT, 0644);
	if (-1 == fd)
		return (-1);
	return (fd);
}

int	fileOpen(const char *path, int flags)
{
	int	fd;

	if (NULL == path)
		return (-1);
	fd = open(path, flags, 0644);
	if (-1 == fd)
		return (-1);
	return (fd);
}

void	fileClose(size_t n, int *fds)
{
	if (NULL == fds || 0 == n)
		return ;
	for (size_t i = 0; i < n; ++i)
	{
		if (*(fds + i) < 0)
			continue;
		close(*(fds + i));
		*(fds + i) = -1;
	}
	return ;
}

# endif // JPR_LIBFILE_IMPLEMENTATION_DONE

#endif // JPR_LIBFILE_IMPLEMENTATION
