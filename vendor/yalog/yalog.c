#include "yalog.h"
#include <pthread.h>

#define RESET "\033[0m"
#define BOLD "\033[1m"

#define BLACK "\033[30m"
#define RED "\033[31m"
#define GREEN "\033[32m"
#define YELLOW "\033[33m"
#define BLUE "\033[34m"
#define MAGENTA "\033[35m"
#define CYAN "\033[36m"
#define WHITE "\033[37m"
#define ORANGE "\033[38;5;208m"
#define GRAY "\x1b[90m"

/**
 * Use of anonymous structure to manage
 * static option data.
 *
 * static struct {
 *     bool quiet;
 * } opts;
 *
 */

static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

static char const *log_level_strings[] = {
	"TRACE", //
	"DEBUG", //
	"INFO",	 //
	"WARN",	 //
	"ERROR", //
	"FATAL"	 //
};

static char const *log_level_colors[] = {CYAN,	 //
										 BLUE,	 //
										 WHITE,	 //
										 YELLOW, //
										 RED,	 //
										 ORANGE};
static char const *log_level_to_string(log_level_t level)
{
	return log_level_strings[level];
}

static char const *log_level_to_color(log_level_t level)
{
	return log_level_colors[level];
}

static void write_to_stream(log_event_t *event)
{
	pthread_mutex_lock(&log_mutex);

	char   buffer[32]		   = {0};
	size_t written_string_size = //
		strftime(buffer,		 //
				 sizeof(buffer), //
				 "%H:%M:%S",	 //
				 event->time	 //
		);

	/* *
	 * Adding terminating char.
	 */
	buffer[written_string_size] = '\0';

	fprintf(event->stream,								 //
			"%s " BOLD "%s%-5s " GRAY "[%s:%d]: " RESET, //
			buffer,										 //
			log_level_to_color(event->level),			 //
			log_level_to_string(event->level),			 //
			event->file,								 //
			event->line									 //
	);
	vfprintf(event->stream, event->format, event->argument_list);
	fprintf(stdout, "\n");
	fflush(stdout);

	pthread_mutex_unlock(&log_mutex);
}

static void initialize_event_time(log_event_t *event)
{
	if (event->time)
	{
		return;
	}

	time_t absolute_time = time(NULL);
	event->time			 = localtime(&absolute_time);
}

void yalog_log(log_level_t const level,	 //
			   char const		*file,	 //
			   uint32_t const	 line,	 //
			   char const		*format, //
			   ...						 //
)
{
	log_event_t event = {
		.format = format, //
		.line	= line,	  //
		.level	= level,  //
		.file	= file,	  //
	};
	initialize_event_time(&event);

	event.stream = (level == LOG_WARN || level == LOG_ERROR || level == LOG_FATAL) ? stderr : stdout;

	va_start(event.argument_list, format);
	write_to_stream(&event);
	va_end(event.argument_list);
}
