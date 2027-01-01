if ENV['COVERAGE']
  require 'simplecov'
  SimpleCov.start do
    add_filter '/test/'
    add_group 'Library', 'lib'
    enable_coverage :branch
    minimum_coverage line: 0, branch: 0  # Don't fail on low coverage initially
  end
end

require 'test/unit'
require 'weakref'
begin
  require 'narray'
rescue LoadError => e
end

begin
  require 'nmatrix/nmatrix'
rescue LoadError => e
end
require 'gsl'

GSL::IEEE.env_setup
GSL::Rng.env_setup

class GSL::TestCase < Test::Unit::TestCase

  def assert_factor(result, expected, factor, desc)
    refute result == expected ? false : (
      expected.zero? ? result != expected :
      (u = result / expected; u > factor || u < 1.0 / factor)),
      '%s (%.18g observed vs %.18g expected)' % [desc, result, expected]
  end

  def assert_rel(result, expected, relerr, desc)
    refute((GSL.isnan?(result) || GSL.isnan?(expected)) ?
       GSL.isnan?(result) != GSL.isnan?(expected) :
      (GSL.isinf?(result) || GSL.isinf?(expected)) ?
       GSL.isinf?(result) != GSL.isinf?(expected) :
      expected.zero? ? result.abs > relerr :
      (result - expected).abs / expected.abs > relerr,
      '%s (%.18g observed vs %.18g expected)' % [desc, result, expected])
  end

  def assert_abs(result, expected, abserr, desc)
    refute((GSL.isnan?(result) || GSL.isnan?(expected)) ?
       GSL.isnan?(result) != GSL.isnan?(expected) :
      (GSL.isinf?(result) || GSL.isinf?(expected)) ?
       GSL.isinf?(result) != GSL.isinf?(expected) :
      (result - expected).abs > abserr,
      '%s (%.18g observed vs %.18g expected)' % [desc, result, expected])
  end

  def assert_int(result, expected, desc)
    assert(result == expected, '%s (%d observed vs %d expected)' % [desc, result, expected])
  end

  def gsl_version_at_least?(major, minor)
    maj, min, = GSL::GSL_VERSION.split('.').map(&:to_i)
    maj > major || (maj == major && min >= minor)
  end

  def assert_tol(a, b, msg)
    assert((a - b).abs < (self.class::EPSREL * GSL.MIN(a.abs, b.abs) + self.class::EPSABS), msg)
  end

  # Assert each element in an enumerable with absolute error.
  def assert_enum_abs(result, expected, abserr, desc)
    assert result.size == expected.size, 'size mismatch.'

    r_enum = result.each
    e_enum = expected.each

    while true
      begin
        res_value = r_enum.next
        exp_value = e_enum.next
        assert_abs res_value, exp_value, abserr, "value mismatch. #{res_value} should be #{exp_value}"
      rescue StopIteration
        break
      end
    end
  end

  # Force several full GC cycles with allocation churn so an object that
  # only a native owner keeps alive is collected if the reference is missing.
  def collect_garbage
    3.times do
      GC.start(full_mark: true, immediate_sweep: true)
      Array.new(32) { GSL::Vector.alloc(16).set_all(1.0) }
    end
  end

  # Build the object on a short-lived thread so no stale VALUE stays on the
  # calling thread's stack: Ruby 3.2 x86_64 Linux scans the stack
  # conservatively and can otherwise keep a wrapper alive past GC.
  def weakref_from_short_lived_thread
    ref = nil
    Thread.new { ref = WeakRef.new(yield) }.join
    ref
  end

end
