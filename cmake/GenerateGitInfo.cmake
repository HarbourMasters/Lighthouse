# Fills the INPUT template with the checkout's git state. The GenerateGitInfo target runs this on every build, and
# configure_file leaves OUTPUT alone when nothing changed.

execute_process(
    COMMAND git branch --show-current
    OUTPUT_VARIABLE GIT_BRANCH
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)

execute_process(
    COMMAND git rev-parse HEAD
    OUTPUT_VARIABLE GIT_COMMIT_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)

# Get only the first 7 characters of the hash
string(SUBSTRING "${GIT_COMMIT_HASH}" 0 7 GIT_COMMIT_HASH)

execute_process(
    COMMAND git describe --tags --abbrev=0 --exact-match HEAD
    OUTPUT_VARIABLE GIT_COMMIT_TAG
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)

configure_file(${INPUT} ${OUTPUT} @ONLY)
