#!/bin/bash 
function compile_and_test {
  bundle install
  rake clobber
  rake compile --silent --quiet
  rake test  
}
printf '%s\n\n' 'Testing without NMATRIX or NARRAY...'
unset NMATRIX
unset NARRAY
compile_and_test

printf '%s\n\n' 'Testing with NMATRIX=1...'
export NMATRIX=1
compile_and_test
unset NMATRIX

printf '%s\n\n' 'Testing with NARRAY=1...'
export NARRAY=1
compile_and_test
unset NARRAY
