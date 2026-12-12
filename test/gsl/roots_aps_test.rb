require 'test_helper'

class RootsApsTest < GSL::TestCase
  EPSREL = 10.0 * GSL::DBL_EPSILON
  EPSABS = 10.0 * GSL::DBL_EPSILON

  def setup
    omit 'GSL 2.9 APS root finder is required' unless gsl_version_at_least?(2, 9)
  end

  def test_aps_constant_and_root
    assert_equal 6, GSL::Root::FSolver::APS
    assert_equal GSL::Root::FSolver::APS, GSL::Root::FSolver::Aps
    assert_equal 0, GSL::Root::FSolver::BISECTION
    assert_equal 2, GSL::Root::FSolver::BRENT
    assert_equal 3, GSL::Root::FdfSolver::NEWTON

    f = GSL::Function.alloc { |x| x * x - 2.0 }
    solver = GSL::Root::FSolver.alloc('aps')
    solver.set(f, 0.0, 2.0)
    40.times do
      solver.iterate
      break if GSL::Root.test_interval(solver.x_lower, solver.x_upper, EPSABS, EPSREL).zero?
    end
    assert_in_delta Math.sqrt(2.0), solver.root, 1e-8
    assert_equal 'aps', solver.name

    by_const = GSL::Root::FSolver.alloc(GSL::Root::FSolver::APS)
    by_const.set(f, 1.0, 2.0)
    20.times { by_const.iterate }
    assert_in_delta Math.sqrt(2.0), by_const.root, 1e-6
  end

  def test_unknown_solver_still_raises
    assert_raise(TypeError) { GSL::Root::FSolver.alloc('no-such-solver') }
    assert_raise(TypeError) { GSL::Root::FSolver.alloc(99) }
  end
end
