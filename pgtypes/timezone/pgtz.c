/*-------------------------------------------------------------------------
 *
 * pgtz.c
 *    Timezone Library Integration Functions
 *
 * Portions Copyright (c) 1996-2021, PostgreSQL Global Development Group
 *
 * IDENTIFICATION
 *    src/timezone/pgtz.c
 *
 *-------------------------------------------------------------------------
 */
#include "postgres.h"

#include <ctype.h>
#include <fcntl.h>
#include <time.h>
#include <dirent.h>
#include <common/hashfn.h>
#include <sys/stat.h>
#include "datatype/timestamp.h"
#include "utils/datetime.h"
#include "utils/date.h"
#include "pgtz.h"
#include "meos_error.h"
#include "meos_tls.h"  /* MEOS: MEOS_TLS */

/**
 * Structure to represent the timezone cache hash table, which extends
 * the `ENTRY` structure used by hsearch
 * https://man7.org/linux/man-pages/man3/hsearch.3.html
 * with the additional field `status` required by `simplehash`
 */
typedef struct
{
  char *key;     /**< timezone name (hashtable key) */
  void *data;    /**< pointer to the timezone structure */
  char status;   /**< hash status */
} tzentry;

static uint32 hash_string_pointer(const char *s);
#define SH_PREFIX tzcache
#define SH_ELEMENT_TYPE tzentry
#define SH_KEY_TYPE const char *
#define SH_KEY key
#define SH_HASH_KEY(tb, key) hash_string_pointer(key)
#define SH_EQUAL(tb, a, b) (strcmp(a, b) == 0)
#define SH_SCOPE static inline
#define SH_RAW_ALLOCATOR palloc0
#define SH_DESTROY tzcache_my_destroy(tzcache)
#define SH_DEFINE
#define SH_DECLARE
#include <lib/simplehash.h>
static void tzcache_my_destroy(tzcache_hash *tb);

/* Size of the timezone hash table */
#define TZCACHE_INITIAL_SIZE 32

/* Function in findtimezone.c */
extern const char *select_default_timezone(const char *share_path);

/* Current session timezone. Per-thread (MEOS_TLS): the session time zone is
 * the temporal-dimension reference frame, the analogue of a geometry's SRID
 * in the spatial dimension. Each thread owns its own so concurrent
 * meos_initialize_timezone() calls cannot race on (or double-free) a shared
 * global. Mirrors the per-thread GEOS/PROJ/PRNG contexts in meos.c. */
MEOS_TLS pg_tz *session_timezone = NULL;

/* Current log timezone (controlled by log_timezone GUC) */
// pg_tz *log_timezone = NULL; /* MEOS */

static bool scan_directory_ci(const char *dirname, const char *fname,
  int fnamelen, char *canonname, int canonnamelen);

/*
 * Helper function borrowed from PostgreSQL file `filemap.c`.
 */
static uint32
hash_string_pointer(const char *s)
{
  unsigned char *ss = (unsigned char *) s;
  return hash_bytes(ss, strlen(s));
}

/*
 * We keep loaded timezones in a hashtable so we don't have to
 * load and parse the TZ definition file every time one is selected.
 * Because we want timezone names to be found case-insensitively,
 * the hash key is the uppercased name of the zone.
 * MEOS: We use a fixed size hash table instead of a dynamic hash table
 * as in the original PG code.
 */
/* MEOS */
// typedef struct {...} pg_tz_cache;

/* Per-thread (MEOS_TLS) to match session_timezone: each thread loads and
 * caches its own time-zone definitions, so pg_tzset() never races. */
static MEOS_TLS tzcache_hash *timezone_cache = NULL;

static bool
init_timezone_hashtable(void)
{
  /* MEOS: Create the timezone hash table */
  timezone_cache = tzcache_create(TZCACHE_INITIAL_SIZE, NULL);
  if (!timezone_cache)
    return false;
  return true;
}

/**
 * @brief Destroy function to free the memory allocated for the hash table
 */
static void tzcache_my_destroy(tzcache_hash *tb)
{
  tzcache_iterator it;
  tzentry *entry;
  tzcache_start_iterate(timezone_cache, &it);
  while ((entry = tzcache_iterate(timezone_cache, &it)) != NULL)
  {
    if (entry->key != NULL)
      pfree(entry->key); 
    if (entry->data != NULL)
      pfree(entry->data);
  }
  tzcache_destroy(tb);
}

/*
 * Return full pathname of timezone data directory
 */
static const char *
pg_TZDIR(void)
{
#ifndef SYSTEMTZDIR
  /* normal case: timezone stuff is under our share dir
   * MEOS: per thread (MEOS_TLS), as the other caches of this file */
  static MEOS_TLS bool done_tzdir = false;
  static MEOS_TLS char tzdir[MAXPGPATH];

  if (done_tzdir)
    return tzdir;

#if defined(MEOS) && MEOS
  /* MEOS
   * Standalone MEOS library: there is no PostgreSQL backend, hence no
   * `my_exec_path` global to derive a share directory from, and platforms
   * that leave SYSTEMTZDIR undefined (notably the MSYS2/UCRT64 Windows
   * build) provide no system zoneinfo path either.  Reading my_exec_path
   * here would not even compile ('my_exec_path' undeclared).  Resolve the
   * zoneinfo directory from the TZDIR environment variable (the standard
   * tzcode convention); if it is unset, fall back to a "share/timezone"
   * directory relative to the process so a consumer that ships a bundled
   * zoneinfo can still load it. */
  const char *tzdir_env = getenv("TZDIR");
  if (tzdir_env && tzdir_env[0])
    strlcpy(tzdir, tzdir_env, sizeof(tzdir));
  else
    strlcpy(tzdir, "share/timezone", sizeof(tzdir));
#else
  get_share_path(my_exec_path, tzdir);
  // strlcpy(tzdir + strlen(tzdir), "/timezone", MAXPGPATH - strlen(tzdir));
  strncpy(tzdir + strlen(tzdir), "/timezone", MAXPGPATH - strlen(tzdir));
#endif /* MEOS */

  done_tzdir = true;
  return tzdir;
#else
  /* we're configured to use system's timezone database */
  return SYSTEMTZDIR;
#endif
}

/*
 * Given a timezone name, open() the timezone data file.  Return the
 * file descriptor if successful, -1 if not.
 *
 * The input name is searched for case-insensitively (we assume that the
 * timezone database does not contain case-equivalent names).
 *
 * If "canonname" is not NULL, then on success the canonical spelling of the
 * given name is stored there (the buffer must be > TZ_STRLEN_MAX bytes!).
 */
int
pg_open_tzfile(const char *name, char *canonname)
{
  char fullname[MAXPGPATH];
  int fullnamelen;
  int orignamelen;

  /* Initialize fullname with base name of tzdata directory */
  // strlcpy(fullname, pg_TZDIR(), sizeof(fullname)); /* MEOS */
  strncpy(fullname, pg_TZDIR(), sizeof(fullname));
  orignamelen = fullnamelen = strlen(fullname);

  if (fullnamelen + 1 + strlen(name) >= MAXPGPATH)
    return -1;        /* not gonna fit */

  /*
   * If the caller doesn't need the canonical spelling, first just try to
   * open the name as-is.  This can be expected to succeed if the given name
   * is already case-correct, or if the filesystem is case-insensitive; and
   * we don't need to distinguish those situations if we aren't tasked with
   * reporting the canonical spelling.
   */
  if (canonname == NULL)
  {
    fullname[fullnamelen] = '/';
    /* test above ensured this will fit: */
    strcpy(fullname + fullnamelen + 1, name);
    int result = open(fullname, O_RDONLY | PG_BINARY, 0);
    if (result >= 0)
      return result;
    /* If that didn't work, fall through to do it the hard way */
    fullname[fullnamelen] = '\0';
  }

  /*
   * Loop to split the given name into directory levels; for each level,
   * search using scan_directory_ci().
   */
  const char *fname = name;
  for (;;)
  {
    const char *slashptr = strchr(fname, '/');
    int fnamelen;
    if (slashptr)
      fnamelen = slashptr - fname;
    else
      fnamelen = strlen(fname);
    if (!scan_directory_ci(fullname, fname, fnamelen,
        fullname + fullnamelen + 1, MAXPGPATH - fullnamelen - 1))
      return -1;
    fullname[fullnamelen++] = '/';
    fullnamelen += strlen(fullname + fullnamelen);
    if (slashptr)
      fname = slashptr + 1;
    else
      break;
  }

  if (canonname)
    // strlcpy(canonname, fullname + orignamelen + 1, TZ_STRLEN_MAX + 1); /* MEOS */
    strncpy(canonname, fullname + orignamelen + 1, TZ_STRLEN_MAX + 1);

  return open(fullname, O_RDONLY | PG_BINARY, 0);
}

/* Function adapted from file fd.c */
/*
 * Alternate version of ReadDir that allows caller to specify the elevel
 * for any error report (whether it's reporting an initial failure of
 * AllocateDir or a subsequent directory read failure).
 *
 * If elevel < ERROR, returns NULL after any error.  With the normal coding
 * pattern, this will result in falling out of the loop immediately as
 * though the directory contained no (more) entries.
 */
struct dirent *
ReadDir(DIR *dir, const char *dirname)
{
  /* Give a generic message for AllocateDir failure, if caller didn't */
  if (dir == NULL)
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "could not open directory \"%s\": %m", dirname);
    return NULL;
  }

  errno = 0;
  struct dirent *dent;
  if ((dent = readdir(dir)) != NULL)
    return dent;

  if (errno)
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "could not read directory \"%s\": %m", dirname);
  return NULL;
}

/*
 * Scan specified directory for a case-insensitive match to fname
 * (of length fnamelen --- fname may not be null terminated!).  If found,
 * copy the actual filename into canonname and return true.
 */
static bool
scan_directory_ci(const char *dirname, const char *fname, int fnamelen,
  char *canonname, int canonnamelen)
{
  // dirdesc = AllocateDir(dirname); /* MEOS */
  DIR *dirdesc = opendir(dirname);

  bool found = false;
  struct dirent *direntry;
  // while ((direntry = ReadDirExtended(dirdesc, dirname, LOG)) != NULL) /* MEOS */
  while ((direntry = ReadDir(dirdesc, dirname)) != NULL)
  {
    /*
     * Ignore . and .., plus any other "hidden" files.  This is a security
     * measure to prevent access to files outside the timezone directory.
     */
    if (direntry->d_name[0] == '.')
      continue;

    if (strlen(direntry->d_name) == (size_t) fnamelen &&
      pg_strncasecmp(direntry->d_name, fname, fnamelen) == 0)
    {
      /* Found our match */
      // strlcpy(canonname, direntry->d_name, canonnamelen); /* MEOS */
      strncpy(canonname, direntry->d_name, canonnamelen);
      found = true;
      break;
    }
  }

  // FreeDir(dirdesc); /* MEOS */
  closedir(dirdesc);

  return found;
}

/*
 * Load a timezone from file or from cache.
 * Does not verify that the timezone is acceptable!
 *
 * "GMT" is always interpreted as the tzparse() definition, without attempting
 * to load a definition from the filesystem.  This has a number of benefits:
 * 1. It's guaranteed to succeed, so we don't have the failure mode wherein
 * the bootstrap default timezone setting doesn't work (as could happen if
 * the OS attempts to supply a leap-second-aware version of "GMT").
 * 2. Because we aren't accessing the filesystem, we can safely initialize
 * the "GMT" zone definition before my_exec_path is known.
 * 3. It's quick enough that we don't waste much time when the bootstrap
 * default timezone setting is later overridden from postgresql.conf.
 */
pg_tz *
pg_tzset(const char *name)
{
  // pg_tz_cache *tzp; /* MEOS */
  struct state tzstate;
  char uppername[TZ_STRLEN_MAX + 1];
  char canonname[TZ_STRLEN_MAX + 1];

  if (strlen(name) > TZ_STRLEN_MAX)
    return NULL;      /* not going to fit */

  if (!timezone_cache)
    if (!init_timezone_hashtable())
      return NULL;

  /*
   * Upcase the given name to perform a case-insensitive hashtable search.
   * (We could alternatively downcase it, but we prefer upcase so that we
   * can get consistently upcased results from tzparse() in case the name is
   * a POSIX-style timezone spec.)
   */
  char *p = uppername;
  while (*name)
    *p++ = pg_toupper((unsigned char) *name++);
  *p = '\0';

  /* MEOS: Look for timezone in the cache */
  tzentry *entry = tzcache_lookup(timezone_cache, uppername);
  /* The zone belongs to the cache, as for PostgreSQL: no caller frees it */
  if (entry)
    return (pg_tz *) entry->data;

  /*
   * "GMT" is always sent to tzparse(), as per discussion above.
   */
  if (strcmp(uppername, "GMT") == 0)
  {
    if (!tzparse(uppername, &tzstate, true))
    {
      /* This really, really should not happen ... */
      meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
        "could not initialize GMT time zone");
      return NULL;
    }
    /* Use uppercase name as canonical */
    strcpy(canonname, uppername);
  }
  else if (tzload(uppername, canonname, &tzstate, true) != 0)
  {
    if (uppername[0] == ':' || !tzparse(uppername, &tzstate, false))
    {
      /* Unknown timezone. Fail our call instead of loading GMT! */
      return NULL;
    }
    /* For POSIX timezone specs, use uppercase name as canonical */
    strcpy(canonname, uppername);
  }

  /* Create the timezone object the cache keeps */
  pg_tz *cached_tz = palloc(sizeof(pg_tz));
  strcpy(cached_tz->TZname, canonname);
  memcpy(&cached_tz->state, &tzstate, sizeof(tzstate));

  /* MEOS: Fill the struct to be added to the hash table */
  bool found;
  entry = tzcache_insert(timezone_cache, uppername, &found);
  if (! found)
  {
    /* MEOS: tzcache_my_destroy frees the key with pfree */
    entry->key = pstrdup(uppername);
    entry->data = cached_tz;
    return cached_tz;
  }

  return NULL;
}

/*
 * Load a fixed-GMT-offset timezone.
 * This is used for SQL-spec SET TIME ZONE INTERVAL 'foo' cases.
 * It's otherwise equivalent to pg_tzset().
 *
 * The GMT offset is specified in seconds, positive values meaning west of
 * Greenwich (ie, POSIX not ISO sign convention).  However, we use ISO
 * sign convention in the displayable abbreviation for the zone.
 *
 * Caution: this can fail (return NULL) if the specified offset is outside
 * the range allowed by the zic library.
 */
pg_tz *
pg_tzset_offset(long gmtoffset)
{
  long absoffset = (gmtoffset < 0) ? -gmtoffset : gmtoffset;
  char offsetstr[64];
  char tzname[256];  /* MEOS Value was 128 */

  snprintf(offsetstr, sizeof(offsetstr), "%02ld", absoffset / SECS_PER_HOUR);
  absoffset %= SECS_PER_HOUR;
  if (absoffset != 0)
  {
    snprintf(offsetstr + strlen(offsetstr),
      sizeof(offsetstr) - strlen(offsetstr), ":%02ld", 
      absoffset / SECS_PER_MINUTE);
    absoffset %= SECS_PER_MINUTE;
    if (absoffset != 0)
      snprintf(offsetstr + strlen(offsetstr),
        sizeof(offsetstr) - strlen(offsetstr), ":%02ld", absoffset);
  }
  if (gmtoffset > 0)
    snprintf(tzname, sizeof(tzname), "<-%s>+%s", offsetstr, offsetstr);
  else
    snprintf(tzname, sizeof(tzname), "<+%s>-%s", offsetstr, offsetstr);

  return pg_tzset(tzname);
}

/*
 * MEOS: Return a copy of a timezone its holder owns, for a holder that
 * outlives the per-thread cache the zones of #pg_tzset belong to; the copy is
 * the one #pg_tzset makes of a zone it loads into the cache
 */
pg_tz *
pg_tz_copy(const pg_tz *tz)
{
  pg_tz *result = palloc(sizeof(pg_tz));
  strcpy(result->TZname, tz->TZname);
  memcpy(&result->state, &tz->state, sizeof(result->state));
  return result;
}

/*
 * MEOS: memoised operating-system default timezone.
 *
 * select_default_timezone() probes the OS timezone through the C library's
 * tzset()/localtime(), which mutate process-global state and therefore race
 * when several threads take the zone of the machine at once: the program
 * runs meos_initialize() once and each worker thread of a host pool (e.g. a
 * Spark local[N>1] pool) may call meos_initialize_timezone() naming no zone,
 * see doc/specs/meos-caches.md. The OS default zone is a process-global,
 * run-invariant property, so identify it exactly once: the first thread to
 * arrive runs the probe while any concurrent threads wait for the result,
 * which is then cached for every later call. No lock is used -- a small
 * atomic state machine (0 unset, 1 in progress, 2 ready) mirrors the
 * lock-free idiom already used for MEOS_ERROR_HANDLER.
 */
static char meos_default_tz_name[TZ_STRLEN_MAX + 1];  /* MEOS */
static int meos_default_tz_state;                     /* MEOS: 0 unset / 1 busy / 2 ready */

static const char *
meos_default_timezone(void)  /* MEOS: probe the OS default zone once, process-wide */
{
  if (__atomic_load_n(&meos_default_tz_state, __ATOMIC_ACQUIRE) != 2)
  {
    int expected = 0;
    if (__atomic_compare_exchange_n(&meos_default_tz_state, &expected, 1,
          false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
    {
      /* This thread owns the one-time probe; concurrent threads wait below. */
      const char *tz = select_default_timezone(NULL);
      if (tz)
        strlcpy(meos_default_tz_name, tz, sizeof(meos_default_tz_name));
      else
        meos_default_tz_name[0] = '\0';
      __atomic_store_n(&meos_default_tz_state, 2, __ATOMIC_RELEASE);
    }
    else
      /* Another thread is probing; spin briefly until it publishes (the
       * probe is a one-time, bounded scan, so this loop is short-lived). */
      while (__atomic_load_n(&meos_default_tz_state, __ATOMIC_ACQUIRE) != 2)
        ;
  }
  return meos_default_tz_name[0] ? meos_default_tz_name : NULL;
}

/*
 * MEOS: the time zone the program names.
 *
 * The session time zone is per thread, yet a host runs its work on threads
 * it does not choose (Go moves a goroutine between threads, a JVM executor
 * and a test host hand work to a pool), so a thread that names no zone takes
 * the zone the program named last, by whichever thread, and the machine's
 * zone only while the program names none. A thread taking it follows each
 * later naming, as PostgreSQL's SET TIME ZONE moves every later statement and
 * as every thread reads the ways file #meos_set_ways_csv names last; a
 * thread naming its own keeps it. The name is copied whole under a lock, the
 * lock-free idiom of #tznames_lock_acquire, and its generation counts the
 * namings, 0 while the program names none.
 */
static char meos_program_tz_name[TZ_STRLEN_MAX + 1];  /* MEOS */
static unsigned int meos_program_tz_gen;               /* MEOS: 0 while none named */
static int32 meos_program_tz_lock;                     /* MEOS: 0 free / 1 held */
/* Whether this thread names its own zone, and the generation of the program
 * zone it takes when it does not */
static MEOS_TLS bool meos_thread_tz_named = false;
static MEOS_TLS unsigned int meos_thread_tz_gen = 0;

/* Acquire the lock of the program zone, as #tznames_lock_acquire */
static void
program_tz_lock_acquire(void)
{
  int32 expected = 0;
  while (! __atomic_compare_exchange_n(&meos_program_tz_lock, &expected, 1,
      false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED))
    expected = 0;
}

/* Release the lock of the program zone, as #tznames_lock_release */
static void
program_tz_lock_release(void)
{
  __atomic_store_n(&meos_program_tz_lock, 0, __ATOMIC_RELEASE);
}

/**
 * @ingroup meos_setup
 * @brief Initialize timezone cache
 * @details A named zone becomes the zone of this thread and the one every
 * thread naming none takes, the last naming winning. `NULL` or empty takes
 * that zone, or the zone of the machine (#meos_default_timezone) while the
 * program names none, or GMT when there is none.
 * @param[in] tz_str Name of the time zone, `NULL` or empty for the local one, or
 * GMT when there is none @nullable
 */
void
meos_initialize_timezone(const char *tz_str)
{
  char program_tz[TZ_STRLEN_MAX + 1];
  bool named = (tz_str != NULL && strlen(tz_str) != 0);
  unsigned int gen = 0;
  if (! named)
  {
    /* The zone the program names, copied whole */
    program_tz_lock_acquire();
    gen = meos_program_tz_gen;
    if (gen != 0)
      strlcpy(program_tz, meos_program_tz_name, sizeof(program_tz));
    program_tz_lock_release();
    tz_str = (gen != 0) ? program_tz :
      /* fetch local timezone (probed once, process-wide -- MEOS) */
      meos_default_timezone();
  }
  if (tz_str == NULL)
    /* default timezone */
    tz_str = "GMT";

#if MEOS
  /* The abbreviations a timestamp may carry, installed once per process */
  if (! pg_tznames_install_default())
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "Failed to install the time zone abbreviations");
#endif

  /* The previous zone stays in the cache, which owns it */
  session_timezone = pg_tzset(tz_str);
  /* The cache of timezone abbreviations may hold the zone just replaced, as
   * PostgreSQL's assign_timezone clears it after a change of timezone */
  ClearTimeZoneAbbrevCache();
  if (! session_timezone)
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "Failed to initialize local timezone");
    return;
  }
  meos_thread_tz_named = named;
  meos_thread_tz_gen = gen;
  if (named)
  {
    /* A zone that loads becomes the zone of the program */
    program_tz_lock_acquire();
    strlcpy(meos_program_tz_name, tz_str, sizeof(meos_program_tz_name));
    unsigned int next = meos_program_tz_gen + 1;
    /* 0 means none named: a wrap skips it */
    __atomic_store_n(&meos_program_tz_gen, next ? next : 1, __ATOMIC_RELEASE);
    program_tz_lock_release();
  }
  return;
}

/*
 * Lazily initialize the session timezone if it has not been set yet.
 *
 * The PostgreSQL extension cannot call meos_initialize_timezone() from
 * _PG_init(): session_timezone is a thread-local (MEOS_TLS) whose dynamic
 * TLS block is not yet usable inside the dlopen() that runs _PG_init(), so
 * touching it there segfaults.  Instead the datetime input/output entry
 * points call this idempotent guard, which runs once on first use (well
 * after the module is fully loaded) and is a no-op afterwards.
 *
 * MEOS: a thread taking the zone of the program (#meos_initialize_timezone)
 * takes it again once the program names another, which one atomic read finds.
 */
void
meos_ensure_timezone(void)
{
  if (session_timezone == NULL ||
      (! meos_thread_tz_named && meos_thread_tz_gen !=
        __atomic_load_n(&meos_program_tz_gen, __ATOMIC_ACQUIRE)))
    meos_initialize_timezone(NULL);
  return;
}

/**
 * @ingroup meos_setup
 * @brief Free the timezone cache
 */
void
meos_finalize_timezone(void)
{
  /* Idempotency: null each slot after destroying it so a second
   * meos_finalize() call does not double-free. */
  if (session_timezone)
  {
    /* The zone belongs to the cache destroyed below */
    session_timezone = NULL;
    meos_thread_tz_named = false;
    meos_thread_tz_gen = 0;
    ClearTimeZoneAbbrevCache();
  }
  if (timezone_cache)
  {
    tzcache_my_destroy(timezone_cache);
    timezone_cache = NULL;
  }
#if MEOS
  /* The GMT timezone state this thread loaded */
  localtime_destroy_gmt();
  /* The abbreviations this thread holds, the last thread freeing them */
  pg_tznames_release_default();
#endif
  return;
}

/*****************************************************************************/
